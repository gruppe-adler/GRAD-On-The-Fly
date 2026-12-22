enum EOnTheFlyPhase
{
	GAMEMASTER,
	OPFOR,
	BLUFOR,
	GAME,
	GAMEOVER, //!< the round is decided: replay, then the end screen
}

[EntityEditorProps(category: "Gruppe Adler", description: "On The Fly Gamemode Manager")]
class GRAD_OnTheFlyManagerClass : GenericEntityClass
{
}

//------------------------------------------------------------------------------------------------
//! Runs the round: phases, spawn markers, barrel capture and win conditions.
//! Everything except the getters for replicated state is server-only code.
class GRAD_OnTheFlyManager : GenericEntity
{
	[Attribute(defvalue: "1000", uiwidget: UIWidgets.Slider, enums: NULL, desc: "How long in milliseconds is the win conditions check interval.", category: "On The Fly - Parameters", params: "1000 60000 1000")]
	protected int m_iCheckInterval;
	
	[Attribute(defvalue: "120", uiwidget: UIWidgets.Slider, enums: NULL, desc: "How long in check cycles the barrel needs to be captured by BLUFOR to win.", category: "On The Fly - Parameters", params: "1 300 1")]
	protected int m_iMaxCaptureTime;
	
	[Attribute(defvalue: "1000", uiwidget: UIWidgets.Slider, enums: NULL, desc: "How far away BLUFOR needs to spawn from OPFOR barrel.", category: "On The Fly - Parameters", params: "1 5000 1")]
	protected int m_iBluforSpawnDistance;
	
	[Attribute(defvalue: "10", uiwidget: UIWidgets.Slider, enums: NULL, desc: "How long in seconds the notifications should be displayed", category: "On The Fly - Parameters", params: "1 30 1")]
	protected int m_iNotificationDuration;
	
	[Attribute(defvalue: "1000", uiwidget: UIWidgets.Slider, enums: NULL, desc: "How long should the tracing distance be to convert map in world coordinates", category: "On The Fly - Parameters", params: "1.0 5000.0 1.0")]
	protected float m_iTracingDistance;
	
	[Attribute(defvalue: "10", uiwidget: UIWidgets.Slider, enums: NULL, desc: "Seconds between the decision of the round and the replay (or the end screen, if there is nothing to replay)", category: "On The Fly - Parameters", params: "1 60 1")]
	protected int m_iGameOverDelay;
	
	[Attribute(defvalue: "10", uiwidget: UIWidgets.Slider, enums: NULL, desc: "Minutes into the GAME phase after which unused fortifications are removed from OPFOR inventories", category: "On The Fly - Parameters", params: "1 60 1")]
	protected int m_iDeleteFortificationsDelay;
	
	protected static const string HINT_TITLE = "On The Fly";
	protected static const int LATE_JOIN_RADIUS = 30; // m around the spawn point of the side
	protected static const float ROAD_SEARCH_RADIUS = 200; // spawn points are moved to a road within this distance
	
	protected bool m_bDebug;
	
	// barrel capture
	protected int m_iCaptureProgress;
	protected bool m_bBluforCaptured;
	
	// result of the round
	protected bool m_bRoundDecided;
	protected string m_sWinnerSide; //!< GRAD_OTF_Utils side key or COA_MissionResultHelper.DRAW
	protected string m_sWinReason;
	
	// a side can only be eliminated once it had somebody in the fight
	protected bool m_bBluforSeen;
	protected bool m_bOpforSeen;
	
	protected IEntity m_OpforBarrel;
	protected IEntity m_BluforFlag;
	protected IEntity m_BluforVehicleSpawn;
	
	// spawn point a commander has picked on the map but not confirmed yet
	protected bool m_bHasSpawnPreview;
	protected int m_aSpawnPreviewPos[2];
	
	// where the sides have spawned, vector.Zero as long as they haven't
	protected vector m_vOpforSpawnPos;
	protected vector m_vBluforSpawnPos;
	
	// center of the no-spawn zone, vector.Zero as long as it isn't shown
	protected vector m_vNoSpawnZonePos;
	
	[RplProp()]
	protected int m_iOnTheFlyPhase;
	
	[RplProp()]
	protected WorldTimestamp m_PhaseStartTime;
	
	protected static GRAD_OnTheFlyManager s_Instance;
	
	//------------------------------------------------------------------------------------------------
	// INIT
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	static GRAD_OnTheFlyManager GetInstance()
	{
		return s_Instance;
	}
	
	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		// execute only on the server
		if (!Replication.IsServer())
			return;
		
		GetGame().GetCallqueue().CallLater(CheckWinConditions, m_iCheckInterval, true);
		
		// the managers of the lobby may not exist yet
		GetGame().GetCallqueue().Call(WaitForSafestart);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void WaitForSafestart()
	{
		COA_SafestartManager safestartManager = COA_SafestartManager.GetInstance();
		if (safestartManager)
			safestartManager.m_OnRoundLive.Insert(OnRoundLive);
		else
			Print("OTF - No COA_SafestartManager in the world, a game master has to start the round", LogLevel.WARNING);
	}
	
	//------------------------------------------------------------------------------------------------
	//! The safestart of the lobby is over
	protected void OnRoundLive()
	{
		// a game master may have started the round already
		if (m_iOnTheFlyPhase == EOnTheFlyPhase.GAMEMASTER)
			SetOnTheFlyPhase(EOnTheFlyPhase.OPFOR);
	}
	
	//------------------------------------------------------------------------------------------------
	// PHASES
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Replicated, valid on server and clients
	int GetOnTheFlyPhase()
	{
		return m_iOnTheFlyPhase;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Seconds since the current phase started. Replicated, valid on server and clients.
	float GetPhaseElapsedSeconds()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world)
			return 0;
		
		return world.GetServerTimestamp().DiffSeconds(m_PhaseStartTime);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server only
	void SetOnTheFlyPhase(int phase)
	{
		if (!Replication.IsServer())
			return;
		
		m_iOnTheFlyPhase = phase;
		
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (world)
			m_PhaseStartTime = world.GetServerTimestamp();
		
		Replication.BumpMe();
		
		Print(string.Format("OTF - Phase '%1' entered (%2)", SCR_Enum.GetEnumName(EOnTheFlyPhase, phase), phase), LogLevel.NORMAL);
		
		ClearSpawnPreview();
		
		GetGame().GetCallqueue().Remove(DeleteFortificationsFromOpforInventories);
		
		switch (phase)
		{
			case EOnTheFlyPhase.GAMEMASTER:
				ResetRound();
				m_vOpforSpawnPos = vector.Zero;
				m_vBluforSpawnPos = vector.Zero;
				m_vNoSpawnZonePos = vector.Zero;
				if (m_OpforBarrel)
					RplComponent.DeleteRplEntity(m_OpforBarrel, false);
				break;
			
			case EOnTheFlyPhase.GAME:
				OnGamePhaseStarted();
				break;
		}
		
		if (phase == EOnTheFlyPhase.GAMEOVER)
			ClearHudOfAll();
		else
			NotifyAllOnPhaseChange(phase);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ResetRound()
	{
		GetGame().GetCallqueue().Remove(StartGameOverPhase);
		
		m_bDebug = false;
		m_iCaptureProgress = 0;
		m_bBluforCaptured = false;
		m_bRoundDecided = false;
		m_sWinnerSide = string.Empty;
		m_sWinReason = string.Empty;
		m_bBluforSeen = false;
		m_bOpforSeen = false;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnGamePhaseStarted()
	{
		ResetRound();
		ResetMissionClock();
		
		GetGame().GetCallqueue().CallLater(DeleteFortificationsFromOpforInventories, m_iDeleteFortificationsDelay * 60 * 1000, false);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Length of the GAME phase in minutes. This is the time limit of the lobby, 0 means no limit.
	protected int GetTimeLimitMinutes()
	{
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (!gamemode)
			return 0;
		
		return gamemode.m_iTimeLimitMinutes;
	}
	
	//------------------------------------------------------------------------------------------------
	//! The lobby shows the remaining time and warns the players, but its clock starts with the end of the
	//! safestart. Our time limit is for the battle, so start it again.
	protected void ResetMissionClock()
	{
		COA_GameTimerManager timerManager = COA_GameTimerManager.GetInstance();
		if (timerManager && GetTimeLimitMinutes() > 0)
			timerManager.m_iTimeMissionEnds = GetGame().GetWorld().GetWorldTime() + GetTimeLimitMinutes() * 60000;
	}
	
	//------------------------------------------------------------------------------------------------
	//! OPFOR commander is done building: show the barrel and the no-spawn zone, then it is BLUFOR's turn
	void FinishOpforPhase()
	{
		if (!Replication.IsServer() || m_iOnTheFlyPhase != EOnTheFlyPhase.OPFOR)
			return;
		
		SetOnTheFlyPhase(EOnTheFlyPhase.BLUFOR);
		
		AddBarrelSpawnRadiusMarkerToAllPlayers();
		AddBarrelMarker();
	}
	
	//------------------------------------------------------------------------------------------------
	// WIN CONDITIONS
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	bool BluforCaptured()
	{
		return m_bBluforCaptured;
	}
	
	//------------------------------------------------------------------------------------------------
	int BluforCapturingProgress()
	{
		return m_iCaptureProgress;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void UpdateBarrelCapture()
	{
		if (m_bBluforCaptured || !m_OpforBarrel)
			return;
		
		GRAD_BarrelSmokeComponent smokeComponent = GRAD_BarrelSmokeComponent.Cast(m_OpforBarrel.FindComponent(GRAD_BarrelSmokeComponent));
		if (!smokeComponent)
			return;
		
		if (!smokeComponent.IsSmoking())
		{
			if (m_iCaptureProgress > 0)
				Print(string.Format("OTF - Capture aborted at %1 of %2", m_iCaptureProgress, m_iMaxCaptureTime), LogLevel.NORMAL);
			
			m_iCaptureProgress = 0;
			return;
		}
		
		if (m_iCaptureProgress == 0)
			Print("OTF - Capture started", LogLevel.NORMAL);
		
		m_iCaptureProgress++;
		
		if (m_iCaptureProgress >= m_iMaxCaptureTime)
			m_bBluforCaptured = true;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void CheckWinConditions()
	{
		// the clock stands still until the battle begins
		if (m_iOnTheFlyPhase < EOnTheFlyPhase.GAME)
			ResetMissionClock();
		
		if (m_iOnTheFlyPhase != EOnTheFlyPhase.GAME || m_bRoundDecided)
			return;
		
		UpdateBarrelCapture();
		
		int bluforAlive = GetAlivePlayersOfSide(GRAD_OTF_Utils.SIDE_BLUFOR);
		int opforAlive = GetAlivePlayersOfSide(GRAD_OTF_Utils.SIDE_OPFOR);
		
		if (bluforAlive > 0)
			m_bBluforSeen = true;
		
		if (opforAlive > 0)
			m_bOpforSeen = true;
		
		// in debug mode we want to test alone without ending the game
		bool bluforEliminated = m_bBluforSeen && bluforAlive == 0 && !m_bDebug;
		bool opforEliminated = m_bOpforSeen && opforAlive == 0 && !m_bDebug;
		
		if (m_bBluforCaptured)
			DecideRound(GRAD_OTF_Utils.SIDE_BLUFOR, "Barrel captured");
		else if (bluforEliminated && opforEliminated)
			DecideRound(COA_MissionResultHelper.DRAW, "Both sides eliminated");
		else if (bluforEliminated)
			DecideRound(GRAD_OTF_Utils.SIDE_OPFOR, "BLUFOR eliminated");
		else if (opforEliminated)
			DecideRound(GRAD_OTF_Utils.SIDE_BLUFOR, "OPFOR eliminated");
		else if (GetTimeLimitMinutes() > 0 && !m_bDebug && GetPhaseElapsedSeconds() >= GetTimeLimitMinutes() * 60)
			DecideRound(GRAD_OTF_Utils.SIDE_OPFOR, "Time is up");
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DecideRound(string winnerSide, string reason)
	{
		m_bRoundDecided = true;
		m_sWinnerSide = winnerSide;
		m_sWinReason = reason;
		
		Print(string.Format("OTF - Round decided: %1 (%2)", winnerSide, reason), LogLevel.NORMAL);
		
		string message;
		if (winnerSide == COA_MissionResultHelper.DRAW)
			message = string.Format("Draw - %1", reason);
		else
			message = string.Format("%1 wins - %2", winnerSide, reason);
		
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			playerController.ShowOverlay(message, m_iGameOverDelay);
		}
		
		GetGame().GetCallqueue().CallLater(StartGameOverPhase, m_iGameOverDelay * 1000, false);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void StartGameOverPhase()
	{
		SetOnTheFlyPhase(EOnTheFlyPhase.GAMEOVER);
		
		// the replay manager ends the round when the playback is over
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (!replayManager || !replayManager.StartReplayForAll())
			EndRound();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Move on to the lobby's end screen with the result of the round
	void EndRound()
	{
		if (!Replication.IsServer())
			return;
		
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (!gamemode)
		{
			Print("OTF - No COA_Gamemode in the world, can't show the end screen", LogLevel.ERROR);
			return;
		}
		
		// an admin may have ended the mission already
		if (gamemode.m_GamemodeState != COA_EGamemodeState.GAME)
			return;
		
		COA_RplBroadcastManager broadcastManager = COA_RplBroadcastManager.GetInstance();
		if (broadcastManager)
			broadcastManager.SetPendingOutroResult(m_sWinnerSide, COA_MissionResultHelper.SanitizeNote(m_sWinReason));
		
		gamemode.AdvanceGamemodeState(true);
	}
	
	//------------------------------------------------------------------------------------------------
	protected int GetAlivePlayersOfSide(string side)
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		int count;
		foreach (int playerId : playerIds)
		{
			if (GRAD_OTF_Utils.GetPlayerSide(playerId) == side && GRAD_OTF_Utils.GetLivingCharacter(playerId))
				count++;
		}
		
		return count;
	}
	
	//------------------------------------------------------------------------------------------------
	// SPAWN MARKERS
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Alternative to clicking on the map (PreviewSpawn/ConfirmSpawn): commanders can place a custom map
	//! marker with the text "opfor" or "blufor", which spawns their side there at once
	void OnSynchedMarkerAdded(SCR_MapMarkerBase marker)
	{
		if (marker.GetType() != SCR_EMapMarkerType.PLACED_CUSTOM)
			return; // only custom markers will have marker text that we need
		
		string markerText = marker.GetCustomText();
		markerText.TrimInPlace();
		markerText.ToLower();
		if (markerText != "debug" && markerText != "opfor" && markerText != "blufor")
			return; // we are only interested in these special markers
		
		int markerOwnerId = marker.GetMarkerOwnerID();
		if (markerOwnerId <= 0)
			return;
		
		Print(string.Format("OTF - Spawn marker '%1' placed by player %2", markerText, markerOwnerId), LogLevel.NORMAL);
		
		string side = GRAD_OTF_Utils.GetPlayerSide(markerOwnerId);
		
		int markerPos[2];
		marker.GetWorldPos(markerPos);
		SnapToNearestRoad(markerPos);
		
		if (markerText == "debug")
		{
			DebugMarkerCreated(markerPos, side, markerOwnerId);
			return;
		}
		
		if (!GRAD_OTF_Utils.IsCommander(markerOwnerId))
		{
			NotifyPlayer(markerOwnerId, "Only the company commander of your side can create a spawn marker.");
			return;
		}
		
		string markerSide = GRAD_OTF_Utils.SIDE_BLUFOR;
		if (markerText == "opfor")
			markerSide = GRAD_OTF_Utils.SIDE_OPFOR;
		
		if (markerSide != side)
		{
			NotifyPlayer(markerOwnerId, "You can only teleport your own faction. Stop trying.");
			return;
		}
		
		TrySpawnSide(markerOwnerId, side, markerPos);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Start a round alone. Disables the win conditions, so on a dedicated server this is for admins only.
	protected void DebugMarkerCreated(int markerPos[2], string side, int playerId)
	{
		if (RplSession.Mode() == RplMode.Dedicated && !SCR_Global.IsAdmin(playerId))
		{
			NotifyPlayer(playerId, "Only admins can start the debug mode.");
			return;
		}
		
		SpawnOpforBarrel(markerPos);
		TeleportSideToMapPos(side, markerPos);
		SetOnTheFlyPhase(EOnTheFlyPhase.GAME);
		m_bDebug = true; // after the phase change, which resets it
	}
	
	//------------------------------------------------------------------------------------------------
	//! Commander clicked on the map: show the position to their whole side, nobody is teleported yet
	void PreviewSpawn(int playerId, int mapPos[2])
	{
		if (!Replication.IsServer() || !GRAD_OTF_Utils.IsCommander(playerId))
			return;
		
		string side = GRAD_OTF_Utils.GetPlayerSide(playerId);
		
		// silently ignore ordinary map clicks: not this side's turn, or it has already spawned
		if (!IsSpawnPhaseOf(side) || (side == GRAD_OTF_Utils.SIDE_OPFOR && m_OpforBarrel))
			return;
		
		// before the checks and the preview, so that everybody sees where they will really spawn
		SnapToNearestRoad(mapPos);
		
		string error = GetSpawnError(side, mapPos);
		if (!error.IsEmpty())
		{
			NotifyPlayer(playerId, error);
			return;
		}
		
		if (!m_bHasSpawnPreview)
			NotifySide(side, "Your commander is choosing a spawn point. Open your map to watch.", playerId);
		
		m_bHasSpawnPreview = true;
		m_aSpawnPreviewPos[0] = mapPos[0];
		m_aSpawnPreviewPos[1] = mapPos[1];
		
		// Sent to the own side only, the enemy must not even receive the position
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			if (GRAD_OTF_Utils.GetPlayerSide(playerController.GetPlayerId()) == side)
				playerController.ShowSpawnPreview(mapPos[0], mapPos[1]);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! Commander confirmed the previewed position
	void ConfirmSpawn(int playerId)
	{
		if (!Replication.IsServer() || !m_bHasSpawnPreview || !GRAD_OTF_Utils.IsCommander(playerId))
			return;
		
		string side = GRAD_OTF_Utils.GetPlayerSide(playerId);
		if (!IsSpawnPhaseOf(side))
			return;
		
		int mapPos[2];
		mapPos[0] = m_aSpawnPreviewPos[0];
		mapPos[1] = m_aSpawnPreviewPos[1];
		
		TrySpawnSide(playerId, side, mapPos);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ClearSpawnPreview()
	{
		if (!m_bHasSpawnPreview)
			return;
		
		m_bHasSpawnPreview = false;
		
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			playerController.HideSpawnPreview();
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool IsSpawnPhaseOf(string side)
	{
		if (side == GRAD_OTF_Utils.SIDE_OPFOR)
			return m_iOnTheFlyPhase == EOnTheFlyPhase.OPFOR;
		
		if (side == GRAD_OTF_Utils.SIDE_BLUFOR)
			return m_iOnTheFlyPhase == EOnTheFlyPhase.BLUFOR;
		
		return false;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Moves the position to the nearest road. Without a road within ROAD_SEARCH_RADIUS it stays as it is.
	protected void SnapToNearestRoad(inout int mapPos[2])
	{
		SCR_AIWorld aiWorld = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		if (!aiWorld)
			return;
		
		RoadNetworkManager roadManager = aiWorld.GetRoadNetworkManager();
		if (!roadManager)
			return;
		
		// distances are measured on the map, the height of the road doesn't matter
		vector center = Vector(mapPos[0], 0, mapPos[1]);
		vector extents = Vector(ROAD_SEARCH_RADIUS, 10000, ROAD_SEARCH_RADIUS);
		
		array<BaseRoad> roads = {};
		roadManager.GetRoadsInAABB(center - extents, center + extents, roads);
		
		float closestDistance = ROAD_SEARCH_RADIUS;
		vector closestPos;
		bool found;
		
		foreach (BaseRoad road : roads)
		{
			array<vector> points = {};
			road.GetPoints(points);
			
			// the points can be far apart on straight roads, so look at the line between them
			for (int i = 1, count = points.Count(); i < count; i++)
			{
				vector start = Vector(points[i - 1][0], 0, points[i - 1][2]);
				vector segment = Vector(points[i][0], 0, points[i][2]) - start;
				
				float lengthSq = segment.LengthSq();
				float fraction = 0;
				if (lengthSq > 0)
					fraction = Math.Clamp(vector.Dot(center - start, segment) / lengthSq, 0, 1);
				
				vector pos = start + segment * fraction;
				float distance = vector.Distance(center, pos);
				if (distance >= closestDistance)
					continue;
				
				closestDistance = distance;
				closestPos = pos;
				found = true;
			}
		}
		
		if (!found)
		{
			Print(string.Format("OTF - No road within %1m of %2, using the original position", ROAD_SEARCH_RADIUS, center), LogLevel.WARNING);
			return;
		}
		
		mapPos[0] = Math.Round(closestPos[0]);
		mapPos[1] = Math.Round(closestPos[2]);
		
		Print(string.Format("OTF - Spawn position moved %1m to the nearest road at %2", closestDistance, closestPos), LogLevel.NORMAL);
	}
	
	//------------------------------------------------------------------------------------------------
	//! \return message for the commander why the side can't spawn there, empty if it can
	protected string GetSpawnError(string side, int mapPos[2])
	{
		BaseWorld world = GetGame().GetWorld();
		vector groundPos = Vector(mapPos[0], world.GetSurfaceY(mapPos[0], mapPos[1]), mapPos[1]);
		if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, groundPos))
			return "You can't spawn in the water.";
		
		if (side == GRAD_OTF_Utils.SIDE_BLUFOR && IsBluforSpawnTooClose(mapPos))
			return string.Format("You need to be at least %1m away from the enemy to spawn.", m_iBluforSpawnDistance);
		
		return string.Empty;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void TrySpawnSide(int commanderId, string side, int mapPos[2])
	{
		if (!IsSpawnPhaseOf(side))
		{
			NotifyPlayer(commanderId, "You can't choose your spawn point in this phase.");
			return;
		}
		
		string error = GetSpawnError(side, mapPos);
		if (!error.IsEmpty())
		{
			NotifyPlayer(commanderId, error);
			return;
		}
		
		ClearSpawnPreview();
		
		if (side == GRAD_OTF_Utils.SIDE_OPFOR)
		{
			// The phase ends with the action on the barrel, see FinishOpforPhase
			SpawnOpforBarrel(mapPos);
			TeleportSideToMapPos(side, mapPos);
			return;
		}
		
		SpawnBluforFlag(mapPos);
		TeleportSideToMapPos(side, mapPos);
		SetOnTheFlyPhase(EOnTheFlyPhase.GAME);
		
		NotifySide(GRAD_OTF_Utils.SIDE_OPFOR, "BLUFOR was teleported. The Battle begins.");
	}
	
	//------------------------------------------------------------------------------------------------
	protected bool IsBluforSpawnTooClose(int mapPos[2])
	{
		if (!m_OpforBarrel)
			return false;
		
		// the barrel can be carried around, so measure from where it is now
		vector barrelPos = m_OpforBarrel.GetOrigin();
		barrelPos[1] = 0;
		vector spawnPos = Vector(mapPos[0], 0, mapPos[1]);
		
		return vector.Distance(barrelPos, spawnPos) < m_iBluforSpawnDistance;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void TeleportSideToMapPos(string side, int mapPos[2])
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			if (GRAD_OTF_Utils.GetPlayerSide(playerId) != side || !GRAD_OTF_Utils.GetLivingCharacter(playerId))
				continue;
			
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (!playerController)
				continue;
			
			Print(string.Format("OTF - Teleporting player %1 (%2) to %3", playerId, side, mapPos), LogLevel.NORMAL);
			playerController.TeleportPlayerToMapPos(playerId, mapPos);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	// NOTIFICATIONS
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	protected array<SCR_PlayerController> GetPlayerControllers()
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		array<SCR_PlayerController> controllers = {};
		foreach (int playerId : playerIds)
		{
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (playerController)
				controllers.Insert(playerController);
		}
		
		return controllers;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void NotifyPlayer(int playerId, string message)
	{
		// "[Title] text" sets the title of the lobby's hint card
		COA_RplBroadcastManager broadcastManager = COA_RplBroadcastManager.GetInstance();
		if (broadcastManager)
			broadcastManager.SendHint(string.Format("[%1] %2", HINT_TITLE, message), playerId);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void NotifySide(string side, string message, int exceptPlayerId = -1)
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			if (playerId != exceptPlayerId && GRAD_OTF_Utils.GetPlayerSide(playerId) == side)
				NotifyPlayer(playerId, message);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void NotifyAllOnPhaseChange(int phase)
	{
		string message = string.Format("New phase '%1' entered.", SCR_Enum.GetEnumName(EOnTheFlyPhase, phase));
		
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			playerController.ShowOverlay(message, m_iNotificationDuration);
		}
		
		NotifyCommanderToSpawn();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Opens the map of the commander whose turn it is and tells them what to do
	protected void NotifyCommanderToSpawn()
	{
		// OPFOR has spawned already, e.g. when their commander reconnects
		if (m_iOnTheFlyPhase == EOnTheFlyPhase.OPFOR && m_OpforBarrel)
			return;
		
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			if (!GRAD_OTF_Utils.IsCommander(playerId) || !IsSpawnPhaseOf(GRAD_OTF_Utils.GetPlayerSide(playerId)))
				continue;
			
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (playerController)
				playerController.OpenSpawnMap();
			
			NotifyPlayer(playerId, "Click on a position on your map. Your team sees your choice. Confirm it with ENTER (gamepad: Y).");
		}
	}
	
	//------------------------------------------------------------------------------------------------
	// JOIN IN PROGRESS
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Server: where somebody who joins this side now has to spawn
	//! \return false as long as the side hasn't spawned, they are teleported with everybody else then
	bool GetLateJoinPosition(string side, out vector position)
	{
		vector center = vector.Zero;
		if (side == GRAD_OTF_Utils.SIDE_OPFOR)
			center = m_vOpforSpawnPos;
		else if (side == GRAD_OTF_Utils.SIDE_BLUFOR)
			center = m_vBluforSpawnPos;
		
		if (center == vector.Zero)
			return false;
		
		if (!SCR_WorldTools.FindEmptyTerrainPosition(position, center, LATE_JOIN_RADIUS))
			position = center;
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server: a player got their character or became a spectator. Give them what the others were sent before.
	void SendRoundStateToPlayer(int playerId)
	{
		SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
		if (!playerController || m_iOnTheFlyPhase == EOnTheFlyPhase.GAMEMASTER || m_iOnTheFlyPhase == EOnTheFlyPhase.GAMEOVER)
			return;
		
		if (m_vNoSpawnZonePos != vector.Zero)
			ShowNoSpawnZone(playerController);
		
		if (!IsSpawnPhaseOf(GRAD_OTF_Utils.GetPlayerSide(playerId)))
			return;
		
		if (m_bHasSpawnPreview)
			playerController.ShowSpawnPreview(m_aSpawnPreviewPos[0], m_aSpawnPreviewPos[1]);
		
		if (GRAD_OTF_Utils.IsCommander(playerId))
			NotifyCommanderToSpawn();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ClearHudOfAll()
	{
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			playerController.ClearOnTheFlyHud();
		}
	}
	
	//------------------------------------------------------------------------------------------------
	// BARREL, FLAG AND MARKERS
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Synchronized marker, visible to everybody
	protected void AddBarrelMarker()
	{
		if (!m_OpforBarrel)
			return;
		
		SCR_MapMarkerManagerComponent markerManager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!markerManager)
			return;
		
		vector barrelPos = m_OpforBarrel.GetOrigin();
		
		SCR_MapMarkerBase barrelMarker = new SCR_MapMarkerBase();
		barrelMarker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
		barrelMarker.SetWorldPos(barrelPos[0], barrelPos[2]);
		barrelMarker.SetCustomText("barrel");
		barrelMarker.SetColorEntry(4); // should be red
		barrelMarker.SetIconEntry(11); // should be flag
		
		markerManager.InsertStaticMarker(barrelMarker, false, true);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void AddBarrelSpawnRadiusMarkerToAllPlayers()
	{
		if (!m_OpforBarrel)
			return;
		
		m_vNoSpawnZonePos = m_OpforBarrel.GetOrigin();
		
		foreach (SCR_PlayerController playerController : GetPlayerControllers())
		{
			ShowNoSpawnZone(playerController);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ShowNoSpawnZone(notnull SCR_PlayerController playerController)
	{
		playerController.AddCircleMarker(m_vNoSpawnZonePos[0] - m_iBluforSpawnDistance, m_vNoSpawnZonePos[2] + m_iBluforSpawnDistance, m_vNoSpawnZonePos[0] + m_iBluforSpawnDistance, m_vNoSpawnZonePos[2] + m_iBluforSpawnDistance);
	}
	
	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnPrefabAtMapPos(ResourceName prefab, int mapPos[2])
	{
		Resource resource = Resource.Load(prefab);
		if (!resource.IsValid())
		{
			Print(string.Format("OTF - Can't load %1", prefab), LogLevel.ERROR);
			return null;
		}
		
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = MapPosToWorldPos(mapPos);
		
		return GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void SpawnOpforBarrel(int mapPos[2])
	{
		// the commander may choose again as long as the OPFOR phase is running
		if (m_OpforBarrel)
			RplComponent.DeleteRplEntity(m_OpforBarrel, false);
		
		m_vOpforSpawnPos = MapPosToWorldPos(mapPos);
		m_OpforBarrel = SpawnPrefabAtMapPos("{832EFDAE1C4B9B65}Prefabs/GRAD_OTF_Opfor_Barrel.et", mapPos);
		
		Print(string.Format("OTF - OPFOR barrel spawned: %1", m_OpforBarrel), LogLevel.NORMAL);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void SpawnBluforFlag(int mapPos[2])
	{
		if (m_BluforFlag)
			RplComponent.DeleteRplEntity(m_BluforFlag, false);
		
		if (m_BluforVehicleSpawn)
			RplComponent.DeleteRplEntity(m_BluforVehicleSpawn, false);
		
		m_vBluforSpawnPos = MapPosToWorldPos(mapPos);
		m_BluforFlag = SpawnPrefabAtMapPos("{D698B2A4491AAC4C}Prefabs/GRAD_OTF_Blufor_Flag.et", mapPos);
		
		// the traffic cone for the vehicle spawn stands next to the flag
		int vehicleSpawnPos[2];
		vehicleSpawnPos[0] = mapPos[0] + 1;
		vehicleSpawnPos[1] = mapPos[1] + 1;
		m_BluforVehicleSpawn = SpawnPrefabAtMapPos("{544543D51890CFF6}Prefabs/GRAD_OTF_Blufor_VehicleSpawn.et", vehicleSpawnPos);
		
		Print(string.Format("OTF - BLUFOR flag spawned: %1", m_BluforFlag), LogLevel.NORMAL);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server only: the traffic cone around which bought vehicles spawn
	IEntity GetBluforVehicleSpawn()
	{
		return m_BluforVehicleSpawn;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Works on server and clients
	vector MapPosToWorldPos(int mapPos[2])
	{
		vector start = Vector(mapPos[0], m_iTracingDistance / 2, mapPos[1]); // start tracing in half tracing distance height
		
		TraceParam trace = new TraceParam();
		trace.Start = start;
		trace.End = start - Vector(0, m_iTracingDistance, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.OCEAN | TraceFlags.ENTS;
		trace.LayerMask = TRACE_LAYER_CAMERA;
		
		float traceDis = GetGame().GetWorld().TraceMove(trace, null);
		
		return start - Vector(0, m_iTracingDistance * traceDis, 0);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DeleteFortificationsFromOpforInventories()
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			if (GRAD_OTF_Utils.GetPlayerSide(playerId) != GRAD_OTF_Utils.SIDE_OPFOR)
				continue;
			
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (playerController)
				playerController.DeleteFortificationsFromInventory();
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void GRAD_OnTheFlyManager(IEntitySource src, IEntity parent)
	{
		if (s_Instance)
		{
			Print("OTF - Only one instance of GRAD_OnTheFlyManager is allowed in the world!", LogLevel.WARNING);
			delete this;
			return;
		}

		s_Instance = this;
		
		SetEventMask(EntityEvent.INIT);
	}
	
	//------------------------------------------------------------------------------------------------
	void ~GRAD_OnTheFlyManager()
	{
		if (s_Instance == this)
			s_Instance = null;
	}
}
