//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController : PlayerController
{
	[Attribute(defvalue: "{257513225CC1D5FB}UI/OTF/OTF_Overlay.layout")]
	protected ResourceName m_sOverlay;
	
	protected static const string OTF_ACTION_CONFIRM_SPAWN = "GRAD_OTF_ConfirmSpawn";
	
	protected Widget m_wOverlayDisplay;
	
	protected static const int OTF_OPEN_MAP_INTERVAL = 500; // ms
	protected static const int OTF_OPEN_MAP_ATTEMPTS = 120;
	protected int m_iOpenMapAttempts;
	
	protected ref GRAD_MapMarkerUI m_MapMarkerUI;
	protected ref SCR_MapMarkerBase m_SpawnPreviewMarker;
	
	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		
		if (System.IsConsoleApp() || m_MapMarkerUI)
			return;
		
		m_MapMarkerUI = new GRAD_MapMarkerUI();
		m_MapMarkerUI.Init();
		
		SCR_MapEntity.GetOnSelection().Insert(OnMapClicked);
		GetGame().GetInputManager().AddActionListener(OTF_ACTION_CONFIRM_SPAWN, EActionTrigger.DOWN, OnConfirmSpawnInput);
	}
	
	//------------------------------------------------------------------------------------------------
	void ~SCR_PlayerController()
	{
		if (m_MapMarkerUI)
			m_MapMarkerUI.Cleanup();
		
		SCR_MapEntity.GetOnSelection().Remove(OnMapClicked);
		
		if (!GetGame())
			return;
		
		if (GetGame().GetInputManager())
			GetGame().GetInputManager().RemoveActionListener(OTF_ACTION_CONFIRM_SPAWN, EActionTrigger.DOWN, OnConfirmSpawnInput);
		
		if (GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(RemoveOverlay);
			GetGame().GetCallqueue().Remove(TryOpenSpawnMap);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	// CHOOSING THE SPAWN POINT
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Whether this is the local player and they are the commander of the side that has to spawn now
	protected bool IsChoosingSpawn()
	{
		// a listen server has the controllers of all players
		if (GetGame().GetPlayerController() != this)
			return false;
		
		int playerId = GetPlayerId();
		if (!GRAD_OTF_Utils.IsCommander(playerId))
			return false;
		
		string side = GRAD_OTF_Utils.GetPlayerSide(playerId);
		EOnTheFlyPhase phase = GRAD_OTF_Utils.GetPhase();
		
		return (phase == EOnTheFlyPhase.OPFOR && side == GRAD_OTF_Utils.SIDE_OPFOR)
			|| (phase == EOnTheFlyPhase.BLUFOR && side == GRAD_OTF_Utils.SIDE_BLUFOR);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server: open the map of this player, they have to choose the spawn point of their side
	void OpenSpawnMap()
	{
		Rpc(RpcDo_Owner_OpenSpawnMap);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OpenSpawnMap()
	{
		m_iOpenMapAttempts = 0;
		GetGame().GetCallqueue().Remove(TryOpenSpawnMap);
		GetGame().GetCallqueue().CallLater(TryOpenSpawnMap, OTF_OPEN_MAP_INTERVAL, true);
	}
	
	//------------------------------------------------------------------------------------------------
	//! The round starts right after the lobby: the phase, the character or its map may not be there yet
	protected void TryOpenSpawnMap()
	{
		m_iOpenMapAttempts++;
		
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (m_iOpenMapAttempts > OTF_OPEN_MAP_ATTEMPTS || (mapEntity && mapEntity.IsOpen()))
		{
			GetGame().GetCallqueue().Remove(TryOpenSpawnMap);
			return;
		}
		
		// don't interrupt somebody who is in a menu
		if (!IsChoosingSpawn() || GetGame().GetMenuManager().IsAnyMenuOpen())
			return;
		
		SCR_ChimeraCharacter character = GRAD_OTF_Utils.GetLivingCharacter(GetPlayerId());
		if (!character)
			return;
		
		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!gadgetManager)
			return;
		
		// already in their hands: it is about to open
		IEntity mapGadget = gadgetManager.GetGadgetByType(EGadgetType.MAP);
		if (mapGadget && gadgetManager.GetHeldGadget() != mapGadget)
			gadgetManager.SetGadgetMode(mapGadget, EGadgetMode.IN_HAND, true);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnMapClicked(vector screenPos)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !IsChoosingSpawn())
			return;
		
		float worldX, worldZ;
		mapEntity.ScreenToWorld(screenPos[0], screenPos[2], worldX, worldZ);
		
		int mapX = worldX;
		int mapZ = worldZ;
		Rpc(RpcAsk_PreviewSpawn, mapX, mapZ);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnConfirmSpawnInput(float value, EActionTrigger reason)
	{
		// only what is visible on the open map can be confirmed
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!mapEntity || !mapEntity.IsOpen() || !m_SpawnPreviewMarker || !IsChoosingSpawn())
			return;
		
		// Enter also finishes typing, e.g. the text of a map marker
		Widget focused = GetGame().GetWorkspace().GetFocusedWidget();
		if (EditBoxWidget.Cast(focused) || MultilineEditBoxWidget.Cast(focused))
			return;
		
		Rpc(RpcAsk_ConfirmSpawn);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_PreviewSpawn(int mapX, int mapZ)
	{
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (!otfManager)
			return;
		
		int mapPos[2];
		mapPos[0] = mapX;
		mapPos[1] = mapZ;
		otfManager.PreviewSpawn(GetPlayerId(), mapPos);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ConfirmSpawn()
	{
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (otfManager)
			otfManager.ConfirmSpawn(GetPlayerId());
	}
	
	//------------------------------------------------------------------------------------------------
	//! Show (or move) the spawn point the commander of this player is considering
	void ShowSpawnPreview(int mapX, int mapZ)
	{
		Rpc(RpcDo_Owner_ShowSpawnPreview, mapX, mapZ);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_ShowSpawnPreview(int mapX, int mapZ)
	{
		RemoveSpawnPreviewMarker();
		
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!markerManager)
			return;
		
		m_SpawnPreviewMarker = new SCR_MapMarkerBase();
		m_SpawnPreviewMarker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
		m_SpawnPreviewMarker.SetWorldPos(mapX, mapZ);
		m_SpawnPreviewMarker.SetCustomText("Commander: spawn here?");
		m_SpawnPreviewMarker.SetColorEntry(4);
		m_SpawnPreviewMarker.SetIconEntry(11);
		
		markerManager.InsertStaticMarker(m_SpawnPreviewMarker, true);
		
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_MAP_CLICK_POINT_ON);
	}
	
	//------------------------------------------------------------------------------------------------
	void HideSpawnPreview()
	{
		Rpc(RpcDo_Owner_HideSpawnPreview);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_HideSpawnPreview()
	{
		RemoveSpawnPreviewMarker();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RemoveSpawnPreviewMarker()
	{
		if (!m_SpawnPreviewMarker)
			return;
		
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		
		// the player may have deleted it from their map already
		if (markerManager && markerManager.GetStaticMarkers().Contains(m_SpawnPreviewMarker))
			markerManager.RemoveStaticMarker(m_SpawnPreviewMarker);
		
		m_SpawnPreviewMarker = null;
	}
	
	//------------------------------------------------------------------------------------------------
	// INVENTORY
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Server only
	void DeleteFortificationsFromInventory()
	{
		IEntity entity = GetControlledEntity();
		if (!entity)
			return;
		
		SCR_InventoryStorageManagerComponent inventoryStorageManager = SCR_InventoryStorageManagerComponent.Cast(entity.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventoryStorageManager)
			return;
		
		array<IEntity> items = {};
		inventoryStorageManager.GetItems(items);
		
		int count;
		foreach (IEntity item : items)
		{
			// Fortification items are identified by the GRAD_PlacementOverrideComponent. The barrel has one
			// as well, but must never disappear.
			if (!item || !item.FindComponent(GRAD_PlacementOverrideComponent) || item.FindComponent(GRAD_BarrelSmokeComponent))
				continue;
			
			RplComponent.DeleteRplEntity(item, false);
			count++;
		}
		
		if (count > 0)
			Print(string.Format("OTF - %1 fortification items deleted from the inventory of player %2", count, GetPlayerId()), LogLevel.NORMAL);
	}
	
	//------------------------------------------------------------------------------------------------
	// MAP
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	void AddCircleMarker(float startX, float startY, float endX, float endY)
	{
		Rpc(RpcDo_Owner_AddCircleMarker, startX, startY, endX, endY);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_AddCircleMarker(float startX, float startY, float endX, float endY)
	{
		if (!m_MapMarkerUI)
			return;
		
		// there is only one no-spawn zone, a new round replaces it
		m_MapMarkerUI.ClearCircles();
		m_MapMarkerUI.AddCircle(startX, startY, endX, endY);
	}
	
	//------------------------------------------------------------------------------------------------
	// OVERLAY
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	void ShowOverlay(string message, int duration)
	{
		Rpc(RpcDo_Owner_ShowOverlay, message, duration);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_ShowOverlay(string message, int duration)
	{
		RemoveOverlay();
		
		m_wOverlayDisplay = GetGame().GetWorkspace().CreateWidgets(m_sOverlay);
		if (!m_wOverlayDisplay)
			return;
		
		TextWidget textWidget = TextWidget.Cast(m_wOverlayDisplay.FindAnyWidget("Text0"));
		if (textWidget)
			textWidget.SetText(message);
		
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.TASK_CREATED);
		
		GetGame().GetCallqueue().CallLater(RemoveOverlay, duration * 1000, false);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Remove the overlay, e.g. for the replay
	void ClearOnTheFlyHud()
	{
		Rpc(RpcDo_Owner_ClearOnTheFlyHud);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_ClearOnTheFlyHud()
	{
		RemoveOverlay();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RemoveOverlay()
	{
		GetGame().GetCallqueue().Remove(RemoveOverlay);
		
		if (m_wOverlayDisplay)
			m_wOverlayDisplay.RemoveFromHierarchy();
		
		m_wOverlayDisplay = null;
	}
	
	//------------------------------------------------------------------------------------------------
	// TELEPORT
	//------------------------------------------------------------------------------------------------

	//------------------------------------------------------------------------------------------------
	void TeleportPlayerToMapPos(int playerId, int mapPos[2])
	{
		Rpc(Rpc_Do_Owner_TeleportPlayerToMapPos, playerId, mapPos);
	}
		
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void Rpc_Do_Owner_TeleportPlayerToMapPos(int playerId, int mapPos[2])
	{
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (!otfManager || !GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId))
		{
			Print("OTF - Player entity or manager missing; skipping teleport", LogLevel.WARNING);
			return;
		}
		
		// spread the players around the position
		vector worldPos;
		for (int attempt = 0; attempt < 5; attempt++)
		{
			int spreadPos[2];
			spreadPos[0] = mapPos[0] + Math.RandomFloat(-30, 30);
			spreadPos[1] = mapPos[1] + Math.RandomFloat(-30, 30);
			
			worldPos = otfManager.MapPosToWorldPos(spreadPos);
			
			if (SCR_Global.TeleportLocalPlayer(worldPos, SCR_EPlayerTeleportedReason.DEFAULT))
			{
				Print(string.Format("OTF - Player with ID %1 successfully teleported to position %2", playerId, worldPos), LogLevel.NORMAL);
				return;
			}
		}
		
		Print(string.Format("OTF - Player with ID %1 NOT successfully teleported to position %2", playerId, worldPos), LogLevel.WARNING);
		SCR_HintManagerComponent.ShowCustomHint("Teleport not successful. Contact your Game Master for manual teleport.", "On The Fly", 10);
	}
}
