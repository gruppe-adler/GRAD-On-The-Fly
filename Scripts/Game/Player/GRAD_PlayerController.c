//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController : PlayerController
{
	[Attribute(defvalue: "{257513225CC1D5FB}UI/OTF/OTF_Overlay.layout")]
	protected ResourceName m_sOverlay;
	
	[Attribute(defvalue: "{B764E0A789AF2F5F}UI/OTF/OTF_CountdownTimer.layout")]
	protected ResourceName m_sCountdownTimer;
	
	protected static const string OTF_ACTION_CONFIRM_SPAWN = "GRAD_OTF_ConfirmSpawn";
	
	protected Widget m_wOverlayDisplay;
	protected Widget m_wClockDisplay;
	
	protected int m_iCountdownDuration;
	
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
			GetGame().GetCallqueue().Remove(UpdateCountdown);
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
	// OVERLAY AND COUNTDOWN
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
		RemoveClock();
		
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
	void ShowCountdown(int duration)
	{
		Rpc(RpcDo_Owner_ShowCountdown, duration);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_ShowCountdown(int duration)
	{
		RemoveOverlay();
		CreateClock();
		
		m_iCountdownDuration = duration;
		UpdateCountdown();
		GetGame().GetCallqueue().CallLater(UpdateCountdown, 1000, true);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Remove overlay and clock, e.g. for the replay
	void ClearOnTheFlyHud()
	{
		Rpc(RpcDo_Owner_ClearOnTheFlyHud);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_ClearOnTheFlyHud()
	{
		RemoveOverlay();
		RemoveClock();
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
	protected void CreateClock()
	{
		RemoveClock();
		m_wClockDisplay = GetGame().GetWorkspace().CreateWidgets(m_sCountdownTimer);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RemoveClock()
	{
		GetGame().GetCallqueue().Remove(UpdateCountdown);
		
		if (m_wClockDisplay)
			m_wClockDisplay.RemoveFromHierarchy();
		
		m_wClockDisplay = null;
	}
	
	//------------------------------------------------------------------------------------------------
	//! \return the text widget of the clock, null if there is none
	protected TextWidget SetClock(int totalSeconds)
	{
		if (!m_wClockDisplay)
			return null;
		
		TextWidget textWidget = TextWidget.Cast(m_wClockDisplay.FindAnyWidget("Text0"));
		if (!textWidget)
			return null;
		
		int minutes = totalSeconds / 60;
		int seconds = totalSeconds - (minutes * 60);
		textWidget.SetText(string.Format("%1:%2", minutes.ToString(2), seconds.ToString(2)));
		
		return textWidget;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void UpdateCountdown()
	{
		TextWidget textWidget = SetClock(m_iCountdownDuration);
		
		if (m_iCountdownDuration > 0)
		{
			m_iCountdownDuration--;
			return;
		}
		
		GetGame().GetCallqueue().Remove(UpdateCountdown);
		
		if (textWidget)
		{
			textWidget.SetColor(new Color(1.0, 0.0, 0.0, 1.0));
			SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.SOUND_SIREN);
		}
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
