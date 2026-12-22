//------------------------------------------------------------------------------------------------
// Sending the replay from the server to the players.
//
// Every player gets their own transfer through their player controller instead of one broadcast to all:
// a broadcast is lost for those who are still loading, and can't be repeated for late joiners.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! A part of the recording as arrays, which is what Rpc can send. Built once, sent to every player.
class GRAD_OTF_ReplayPacket : Managed
{
	ref array<float> m_aPlayerTimes = {};
	ref array<int> m_aPlayerIds = {};
	ref array<string> m_aPlayerSides = {};
	ref array<vector> m_aPlayerPositions = {};
	ref array<float> m_aPlayerYaws = {};
	ref array<int> m_aPlayerAlive = {}; //!< 0 or 1
	ref array<string> m_aPlayerRoles = {};
	ref array<RplId> m_aPlayerVehicles = {};
	
	ref array<float> m_aVehicleTimes = {};
	ref array<RplId> m_aVehicleIds = {};
	ref array<string> m_aVehiclePrefabs = {};
	ref array<string> m_aVehicleSides = {};
	ref array<vector> m_aVehiclePositions = {};
	ref array<float> m_aVehicleYaws = {};
	
	ref array<float> m_aShotTimes = {};
	ref array<vector> m_aShotFrom = {};
	ref array<vector> m_aShotTo = {};
	
	ref array<int> m_aExplosiveKinds = {};
	ref array<vector> m_aExplosivePositions = {};
	ref array<vector> m_aExplosiveEndPositions = {};
	ref array<float> m_aExplosiveStartTimes = {};
	ref array<float> m_aExplosiveEndTimes = {};
	ref array<int> m_aExplosiveColors = {};
	
	//------------------------------------------------------------------------------------------------
	void AddFrame(notnull GRAD_OTF_ReplayFrame frame)
	{
		foreach (GRAD_OTF_PlayerSnapshot player : frame.m_aPlayers)
		{
			m_aPlayerTimes.Insert(frame.m_fTime);
			m_aPlayerIds.Insert(player.m_iPlayerId);
			m_aPlayerSides.Insert(player.m_sSide);
			m_aPlayerPositions.Insert(player.m_vPosition);
			m_aPlayerYaws.Insert(player.m_fYaw);
			int alive = player.m_bAlive;
			m_aPlayerAlive.Insert(alive);
			m_aPlayerRoles.Insert(player.m_sRole);
			m_aPlayerVehicles.Insert(player.m_VehicleId);
		}
		
		foreach (GRAD_OTF_VehicleSnapshot vehicle : frame.m_aVehicles)
		{
			m_aVehicleTimes.Insert(frame.m_fTime);
			m_aVehicleIds.Insert(vehicle.m_VehicleId);
			m_aVehiclePrefabs.Insert(vehicle.m_sPrefab);
			m_aVehicleSides.Insert(vehicle.m_sSide);
			m_aVehiclePositions.Insert(vehicle.m_vPosition);
			m_aVehicleYaws.Insert(vehicle.m_fYaw);
		}
		
		foreach (GRAD_OTF_ShotSnapshot shot : frame.m_aShots)
		{
			m_aShotTimes.Insert(frame.m_fTime);
			m_aShotFrom.Insert(shot.m_vFrom);
			m_aShotTo.Insert(shot.m_vTo);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void AddExplosive(notnull GRAD_OTF_ExplosiveEvent explosive)
	{
		m_aExplosiveKinds.Insert(explosive.m_eKind);
		m_aExplosivePositions.Insert(explosive.m_vPosition);
		m_aExplosiveEndPositions.Insert(explosive.m_vEndPosition);
		m_aExplosiveStartTimes.Insert(explosive.m_fStartTime);
		m_aExplosiveEndTimes.Insert(explosive.m_fEndTime);
		m_aExplosiveColors.Insert(explosive.m_iColor);
	}
}

//------------------------------------------------------------------------------------------------
//! The channel is reliable and ordered: the end of a transfer never overtakes its data
modded class SCR_PlayerController
{
	//------------------------------------------------------------------------------------------------
	// CLIENT -> SERVER
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	void OTF_RequestReplay()
	{
		Rpc(RpcAsk_OTF_RequestReplay);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_OTF_RequestReplay()
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.StartTransfer(GetPlayerId());
	}
	
	//------------------------------------------------------------------------------------------------
	// SERVER -> CLIENT
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	void OTF_PrepareReplay(float startTime, float duration, float speed)
	{
		Rpc(RpcDo_Owner_OTF_PrepareReplay, startTime, duration, speed);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_PrepareReplay(float startTime, float duration, float speed)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.PrepareReplay(startTime, duration, speed);
	}
	
	//------------------------------------------------------------------------------------------------
	//! \param[in] progress how much of the replay the player has after this packet, 0 to 1
	void OTF_SendReplayPacket(notnull GRAD_OTF_ReplayPacket p, float progress)
	{
		// Rpc accepts 8 parameters at most
		if (!p.m_aPlayerTimes.IsEmpty())
			Rpc(RpcDo_Owner_OTF_ReplayPlayers, p.m_aPlayerTimes, p.m_aPlayerIds, p.m_aPlayerSides, p.m_aPlayerPositions, p.m_aPlayerYaws, p.m_aPlayerAlive, p.m_aPlayerRoles, p.m_aPlayerVehicles);
		
		if (!p.m_aVehicleTimes.IsEmpty())
			Rpc(RpcDo_Owner_OTF_ReplayVehicles, p.m_aVehicleTimes, p.m_aVehicleIds, p.m_aVehiclePrefabs, p.m_aVehicleSides, p.m_aVehiclePositions, p.m_aVehicleYaws);
		
		if (!p.m_aShotTimes.IsEmpty())
			Rpc(RpcDo_Owner_OTF_ReplayShots, p.m_aShotTimes, p.m_aShotFrom, p.m_aShotTo);
		
		if (!p.m_aExplosiveKinds.IsEmpty())
			Rpc(RpcDo_Owner_OTF_ReplayExplosives, p.m_aExplosiveKinds, p.m_aExplosivePositions, p.m_aExplosiveEndPositions, p.m_aExplosiveStartTimes, p.m_aExplosiveEndTimes, p.m_aExplosiveColors);
		
		Rpc(RpcDo_Owner_OTF_ReplayProgress, progress);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_ReplayPlayers(array<float> times, array<int> playerIds, array<string> sides, array<vector> positions, array<float> yaws, array<int> alive, array<string> roles, array<RplId> vehicleIds)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.ReceivePlayers(times, playerIds, sides, positions, yaws, alive, roles, vehicleIds);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_ReplayVehicles(array<float> times, array<RplId> vehicleIds, array<string> prefabs, array<string> sides, array<vector> positions, array<float> yaws)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.ReceiveVehicles(times, vehicleIds, prefabs, sides, positions, yaws);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_ReplayShots(array<float> times, array<vector> from, array<vector> to)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.ReceiveShots(times, from, to);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_ReplayExplosives(array<int> kinds, array<vector> positions, array<vector> endPositions, array<float> startTimes, array<float> endTimes, array<int> colors)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.ReceiveExplosives(kinds, positions, endPositions, startTimes, endTimes, colors);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_ReplayProgress(float progress)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.ReceiveProgress(progress);
	}
	
	//------------------------------------------------------------------------------------------------
	//! \param[in] elapsed seconds since the others started watching
	void OTF_BeginReplay(float elapsed)
	{
		Rpc(RpcDo_Owner_OTF_BeginReplay, elapsed);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_BeginReplay(float elapsed)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.BeginPlayback(elapsed);
	}
	
	//------------------------------------------------------------------------------------------------
	void OTF_CloseReplay()
	{
		Rpc(RpcDo_Owner_OTF_CloseReplay);
	}
	
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_Owner_OTF_CloseReplay()
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.CloseReplay();
	}
}
