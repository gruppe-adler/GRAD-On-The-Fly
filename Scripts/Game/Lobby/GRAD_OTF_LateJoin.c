//------------------------------------------------------------------------------------------------
// JOIN IN PROGRESS
//
// The COALITION Lobby puts late joiners into the spectator and leaves them there:
// - m_bLockUnusedSlots locks all open slots when the safestart ends (switched off in our layers)
// - the slotting phase stays where the admin left it. If the mission was started before the last
//   phase, only the slots open by then (e.g. leaders and medics) can be taken for the rest of the round
// - nothing tells them that they could take a slot
// - the slotting menu only lets them spawn if it is showing the side of their slot, which fails e.g. when an
//   admin puts them into a slot
// - they would spawn at the spawn point of the lobby, far away from their side
//
// With open slots we also have to make sure that nobody uses them to get a second life.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
modded class COA_Gamemode
{
	//------------------------------------------------------------------------------------------------
	override protected void OnGamemodeStateChanged()
	{
		// before super, which lets the players in
		if (Replication.IsServer() && m_GamemodeState == COA_EGamemodeState.GAME)
		{
			// step by step: each step also draws the slots that are given away by roll, until then they stay closed
			while (m_SlottingState < COA_ESlottingState.EVERYONE)
				AdvanceSlottingState();
		}
		
		super.OnGamemodeStateChanged();
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_PlayerRplToAuthorityManager
{
	//------------------------------------------------------------------------------------------------
	//! Server: a player wants to take or leave a slot
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override protected void RpcAsk_UpdateSlotPlayerID(int slotId, int playerId)
	{
		if (!IsCallerAdmin())
		{
			string error = GRAD_OTF_LateJoin.GetSlotChangeError(GetCallerPlayerId());
			if (!error.IsEmpty())
			{
				COA_RplBroadcastManager broadcastManager = COA_RplBroadcastManager.GetInstance();
				if (broadcastManager)
					broadcastManager.SendHint("[On The Fly] " + error, GetCallerPlayerId());
				
				return;
			}
		}
		
		super.RpcAsk_UpdateSlotPlayerID(slotId, playerId);
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_SlottingManager
{
	protected static const int OTF_SPAWN_CHECK_DELAY = 1000; // ms
	
	//------------------------------------------------------------------------------------------------
	override void UpdateSlotPlayerID(int slotId, int playerId = -1)
	{
		super.UpdateSlotPlayerID(slotId, playerId);
		
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (playerId > 0 && Replication.IsServer() && gamemode && gamemode.m_GamemodeState == COA_EGamemodeState.GAME)
			GetGame().GetCallqueue().CallLater(OTF_EnsureSpawned, OTF_SPAWN_CHECK_DELAY, false, playerId);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server: normally the slotting menu of the player has asked for the character by now
	protected void OTF_EnsureSpawned(int playerId)
	{
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (!gamemode || gamemode.m_GamemodeState != COA_EGamemodeState.GAME)
			return;
		
		if (!IsPlayerInASlot(playerId) || IsPlayerConsideredDead(playerId) || GRAD_OTF_Utils.GetLivingCharacter(playerId))
			return;
		
		gamemode.QueuePlayerInitialization(playerId);
	}
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_LateJoin
{
	//------------------------------------------------------------------------------------------------
	//! Server. Once the round is live, a slot is for good: neither the dead nor the living may swap it for
	//! a fresh character with a full wallet. Only somebody without a slot can take one.
	//! \return why the player can't change slots now, empty if they can
	static string GetSlotChangeError(int playerId)
	{
		if (GRAD_OTF_Utils.GetPhase() == EOnTheFlyPhase.GAMEOVER)
			return "The round is over. You can take a slot in the next one.";
		
		COA_SafestartManager safestartManager = COA_SafestartManager.GetInstance();
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!safestartManager || !slottingManager || !safestartManager.IsRoundLive())
			return string.Empty;
		
		if (slottingManager.IsPlayerInASlot(playerId))
			return "You can't change your slot during the round. Ask an admin.";
		
		return string.Empty;
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_GamemodeManager
{
	//------------------------------------------------------------------------------------------------
	override bool InitilizePlayer(int playerId, int spawnPointID = -1, RplId entityRplID = RplId.Invalid())
	{
		// Somebody who reconnects during the replay watches it like everybody else
		if (GRAD_OTF_Utils.GetPhase() == EOnTheFlyPhase.GAMEOVER && EnsureManagersReady())
		{
			int slotId = m_SlottingManager.GetPlayerSlotID(playerId);
			if (slotId != -1 && !m_SlottingManager.IsPlayerConsideredDead(playerId))
				m_SlottingManager.UpdateSlotDeathState(slotId, true);
		}
		
		return super.InitilizePlayer(playerId, spawnPointID, entityRplID);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Late joiners start where their side has spawned. The spawn point of the lobby stays where it is: it
	//! is replicated to everybody, moving it there would give the position away to the enemy.
	override protected COA_PlayerCharacter SpawnPlayableCharacter(int playerId, int spawnPointID, RplId EntityRplID)
	{
		COA_PlayerCharacter character = super.SpawnPlayableCharacter(playerId, spawnPointID, EntityRplID);
		
		// a chosen spawn point (respawn menu) takes precedence
		if (!character || spawnPointID != -1 || EntityRplID != RplId.Invalid())
			return character;
		
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		vector spawnPos;
		if (!otfManager || !otfManager.GetLateJoinPosition(GRAD_OTF_Utils.GetPlayerSide(playerId), spawnPos))
			return character;
		
		vector transform[4];
		character.GetWorldTransform(transform);
		transform[3] = spawnPos;
		character.Teleport(transform);
		
		Print(string.Format("OTF - Late joiner %1 spawned with their side at %2", playerId, spawnPos), LogLevel.NORMAL);
		return character;
	}
	
	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerInitialized(int playerId, IEntity playerCharacter, RplComponent playerRplComp, bool isSpectator)
	{
		super.OnPlayerInitialized(playerId, playerCharacter, playerRplComp, isSpectator);
		
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (otfManager)
			otfManager.SendRoundStateToPlayer(playerId);
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_PlayerControllerManager
{
	protected static const int OTF_OFFER_SLOTS_DELAY = 1500; // ms
	
	protected bool m_bOTFSlotsOffered;
	
	//------------------------------------------------------------------------------------------------
	//! Client: the local player is a spectator now
	override void InitilizeLocalSpectator(IEntity playerCharacter)
	{
		super.InitilizeLocalSpectator(playerCharacter);
		
		if (m_Gamemode.m_GamemodeState != COA_EGamemodeState.GAME)
			return;
		
		// joined during the replay, or was still loading when it was sent
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (GRAD_OTF_Utils.GetPhase() == EOnTheFlyPhase.GAMEOVER)
		{
			SCR_PlayerController playerController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
			if (playerController && replayManager && !replayManager.GetData())
				playerController.OTF_RequestReplay();
			
			return;
		}
		
		// The lobby may initialize a joining player twice and closes all menus each time, so wait for the last one
		GetGame().GetCallqueue().Remove(OTF_OfferSlots);
		if (!m_bOTFSlotsOffered)
			GetGame().GetCallqueue().CallLater(OTF_OfferSlots, OTF_OFFER_SLOTS_DELAY, false);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Client: show the slots to a late joiner. Only once, they may prefer to watch.
	protected void OTF_OfferSlots()
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		COA_PlayerMenuManager menuManager = COA_PlayerMenuManager.GetInstance();
		if (!slottingManager || !menuManager || GRAD_OTF_Utils.GetPhase() == EOnTheFlyPhase.GAMEOVER)
			return;
		
		if (m_Gamemode.m_GamemodeState != COA_EGamemodeState.GAME || slottingManager.IsPlayerInASlot(SCR_PlayerController.GetLocalPlayerId()))
			return;
		
		m_bOTFSlotsOffered = true;
		menuManager.OpenSlottingMenu();
		SCR_HintManagerComponent.ShowCustomHint("The round is already running. Take a free slot to join your side, or watch as a spectator. Hold U (gamepad: View) to open the slots again.", "On The Fly", 15);
	}
	
	//------------------------------------------------------------------------------------------------
	void ~COA_PlayerControllerManager()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(OTF_OfferSlots);
	}
}
