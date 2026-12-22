[ComponentEditorProps(category: "Gruppe Adler/Replay", description: "Records the round and plays it back on the map of all players. Belongs on the gamemode entity.")]
class GRAD_OTF_ReplayManagerClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! Ported from Breaking Contact.
//!
//! Server: records a frame every few seconds during the GAME phase. When the round is decided,
//! GRAD_OnTheFlyManager calls StartReplayForAll: everybody becomes a spectator, the recording is sent to
//! every player in packets (see GRAD_OTF_ReplayTransfer.c) and played back. Afterwards the manager is told
//! to end the round.
//! Players: collect the packets, open the replay map and advance the playback clock. The drawing is done by
//! GRAD_OTF_ReplayMapLayer, which reads the current frame from here.
class GRAD_OTF_ReplayManager : ScriptComponent
{
	[Attribute("3", UIWidgets.EditBox, "Seconds between two recorded frames", params: "1 30")]
	protected float m_fRecordingInterval;
	
	[Attribute("60", UIWidgets.EditBox, "Longest playback in seconds. Longer rounds are played faster.", params: "10 600")]
	protected float m_fMaxPlaybackDuration;
	
	protected static const ResourceName MAP_CONFIG = "{67C1A0F3911C2B01}Configs/Map/OTF_ReplayMap.conf";
	protected static const ResourceName MAP_LAYOUT = "{F87BB6B065B395D0}UI/layouts/Map/MapMenu.layout";
	protected static const ResourceName LOADING_LAYOUT = "{67C1A0F3911C2B02}UI/OTF/OTF_ReplayLoading.layout";
	
	protected static const int FRAMES_PER_PACKET = 10;
	protected static const int PACKET_DELAY = 100;				// ms, spreads the network load
	protected static const int SPECTATOR_DELAY = 3000;			// ms until everybody is in the spectator menu
	protected static const int PLAYBACK_START_DELAY = 2000;		// ms between the last packet and the playback
	protected static const float PLAYBACK_END_MARGIN = 6;		// s for opening the map and a look at the last frame
	protected static const int PLAYBACK_INTERVAL = 100;			// ms
	
	protected static const float FOCUS_MARGIN = 200;			// m around the area of the round
	
	protected static const int EXPLOSIVE_INTERVAL = 50;			// ms
	protected static const int EXPLOSIVE_CARRIED_TICKS = 20;	// look at carried explosives only every n-th time
	protected static const float DEDUPE_SECONDS = 1;
	protected static const float DEDUPE_METERS = 2;
	
	protected static const float SHOT_LENGTH = 300;				// m
	protected static const int MAX_SHOTS_PER_FRAME = 60;
	
	protected static const int MENU_WAIT_ATTEMPTS = 25;			// x 200 ms
	
	protected static GRAD_OTF_ReplayManager s_Instance;
	
	protected ref GRAD_OTF_ReplayData m_Recording; //!< server
	protected ref GRAD_OTF_ReplayData m_Data; //!< what the local player has received, null when there is no replay
	
	// recording
	protected bool m_bRecording;
	protected int m_iExplosiveTick;
	protected ref array<IEntity> m_aVehicles = {};
	protected ref array<ref GRAD_OTF_TrackedExplosive> m_aTrackedExplosives = {};
	protected ref array<ref GRAD_OTF_ShotSnapshot> m_aPendingShots = {};
	protected ref map<int, ref GRAD_OTF_PlayerSnapshot> m_mLastAlive = new map<int, ref GRAD_OTF_PlayerSnapshot>();
	
	// sending
	protected bool m_bReplayRunning; //!< from the start of the sending to the end of the playback
	protected bool m_bBeginScheduled;
	protected float m_fBeginTime; //!< when the playback started for everybody, 0 before that
	protected ref array<ref GRAD_OTF_ReplayPacket> m_aPackets = {};
	protected ref map<int, int> m_mTransfers = new map<int, int>(); //!< player id -> next packet
	
	// playback
	protected bool m_bPlaying;
	protected float m_fBeginOffset; //!< late joiners start in the middle
	protected float m_fPlaybackStart;
	protected float m_fPlaybackTime;
	protected int m_iCurrentFrame;
	protected Widget m_wMapRoot; //!< only when the map is not shown in the spectator menu
	protected Widget m_wLoading;
	
	//------------------------------------------------------------------------------------------------
	static GRAD_OTF_ReplayManager GetInstance()
	{
		return s_Instance;
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		
		if (!GetGame().InPlayMode())
			return;
		
		s_Instance = this;
		
		if (!Replication.IsServer())
			return;
		
		GetGame().GetCallqueue().CallLater(RecordingTick, m_fRecordingInterval * 1000, true);
		GetGame().GetCallqueue().CallLater(ExplosiveTick, EXPLOSIVE_INTERVAL, true);
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (s_Instance == this)
			s_Instance = null;
		
		ScriptCallQueue callqueue = GetGame().GetCallqueue();
		if (callqueue)
		{
			callqueue.Remove(RecordingTick);
			callqueue.Remove(ExplosiveTick);
			callqueue.Remove(StartSending);
			callqueue.Remove(SendTick);
			callqueue.Remove(BeginPlaybackForAll);
			callqueue.Remove(FinishReplay);
			callqueue.Remove(OpenReplayMap);
			callqueue.Remove(UpdatePlayback);
			callqueue.Remove(FocusMap);
		}
		
		super.OnDelete(owner);
	}
	
	//------------------------------------------------------------------------------------------------
	protected static float GetTime()
	{
		return GetGame().GetWorld().GetWorldTime() / 1000;
	}
	
	//------------------------------------------------------------------------------------------------
	// RECORDING (server)
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	protected void RecordingTick()
	{
		EOnTheFlyPhase phase = GRAD_OTF_Utils.GetPhase();
		
		if (phase == EOnTheFlyPhase.GAME)
		{
			if (!m_bRecording)
				StartRecording();
			
			RecordFrame();
		}
		else if (m_bRecording && phase != EOnTheFlyPhase.GAMEOVER)
		{
			// a game master went back to an earlier phase
			m_bRecording = false;
			Print("OTF Replay - Recording aborted", LogLevel.NORMAL);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void StartRecording()
	{
		m_Recording = new GRAD_OTF_ReplayData();
		m_mLastAlive.Clear();
		m_aPendingShots.Clear();
		m_bRecording = true;
		
		Print("OTF Replay - Recording started", LogLevel.NORMAL);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RecordFrame()
	{
		GRAD_OTF_ReplayFrame frame = new GRAD_OTF_ReplayFrame();
		frame.m_fTime = GetTime();
		
		RecordPlayers(frame);
		RecordVehicles(frame);
		
		foreach (GRAD_OTF_ShotSnapshot shot : m_aPendingShots)
		{
			frame.m_aShots.Insert(shot);
		}
		m_aPendingShots.Clear();
		
		m_Recording.m_aFrames.Insert(frame);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RecordPlayers(GRAD_OTF_ReplayFrame frame)
	{
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			GRAD_OTF_PlayerSnapshot snapshot = new GRAD_OTF_PlayerSnapshot();
			snapshot.m_iPlayerId = playerId;
			snapshot.m_VehicleId = RplId.Invalid();
			
			SCR_ChimeraCharacter character = GRAD_OTF_Utils.GetLivingCharacter(playerId);
			if (character)
			{
				snapshot.m_sSide = GRAD_OTF_Utils.GetPlayerSide(playerId);
				snapshot.m_vPosition = character.GetOrigin();
				snapshot.m_fYaw = character.GetYawPitchRoll()[0];
				snapshot.m_bAlive = true;
				snapshot.m_sRole = GetRoleIcon(playerId);
				
				Vehicle vehicle = Vehicle.Cast(CompartmentAccessComponent.GetVehicleIn(character));
				if (vehicle)
				{
					RegisterVehicle(vehicle);
					snapshot.m_VehicleId = GetRplId(vehicle);
				}
				
				m_mLastAlive.Set(playerId, snapshot);
			}
			else
			{
				// dead players control a spectator far away, keep showing them where they fell
				GRAD_OTF_PlayerSnapshot last;
				if (!m_mLastAlive.Find(playerId, last))
					continue;
				
				snapshot.m_sSide = last.m_sSide;
				snapshot.m_vPosition = last.m_vPosition;
				snapshot.m_fYaw = last.m_fYaw;
				snapshot.m_sRole = last.m_sRole;
			}
			
			frame.m_aPlayers.Insert(snapshot);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! Icon of the lobby slot of a player
	protected string GetRoleIcon(int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return "rifleman";
		
		COA_SlotData slotData = slottingManager.GetPlayerSlotData(playerId);
		if (!slotData)
			return "rifleman";
		
		string role = SCR_Enum.GetEnumName(COA_EGearRole, slotData.GetSlotRole());
		
		if (role.Contains("TEAM_LEAD"))
			return "teamleader";
		
		if (role.Contains("LEAD") || role.Contains("COMMANDER") || role.Contains("SERGEANT"))
			return "squadleader";
		
		if (role.Contains("MEDIC"))
			return "medic";
		
		if (role.Contains("ANTITANK"))
			return "at";
		
		if (role.Contains("AUTOMATIC") || role.Contains("MACHINEGUN"))
			return "mg";
		
		if (role.Contains("GRENADIER"))
			return "explosive";
		
		if (role.Contains("ENGINEER") || role.Contains("DEMO"))
			return "engineer";
		
		if (role.Contains("SNIPER") || role.Contains("SPOTTER"))
			return "recon";
		
		return "rifleman";
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server: show a vehicle in the replay even if nobody uses it. Used ones are added by themselves.
	void RegisterVehicle(IEntity entity)
	{
		if (Vehicle.Cast(entity) && !m_aVehicles.Contains(entity))
			m_aVehicles.Insert(entity);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void RecordVehicles(GRAD_OTF_ReplayFrame frame)
	{
		for (int i = m_aVehicles.Count() - 1; i >= 0; i--)
		{
			IEntity vehicle = m_aVehicles[i];
			if (!vehicle)
			{
				m_aVehicles.Remove(i);
				continue;
			}
			
			EntityPrefabData prefabData = vehicle.GetPrefabData();
			RplId vehicleId = GetRplId(vehicle);
			if (!prefabData || !vehicleId.IsValid())
				continue;
			
			GRAD_OTF_VehicleSnapshot snapshot = new GRAD_OTF_VehicleSnapshot();
			snapshot.m_VehicleId = vehicleId;
			snapshot.m_sPrefab = prefabData.GetPrefabName();
			snapshot.m_vPosition = vehicle.GetOrigin();
			snapshot.m_fYaw = vehicle.GetYawPitchRoll()[0];
			
			foreach (GRAD_OTF_PlayerSnapshot player : frame.m_aPlayers)
			{
				if (player.m_bAlive && player.m_VehicleId == vehicleId)
				{
					snapshot.m_sSide = player.m_sSide;
					break;
				}
			}
			
			frame.m_aVehicles.Insert(snapshot);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected RplId GetRplId(IEntity entity)
	{
		RplComponent rplComponent = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rplComponent)
			return RplId.Invalid();
		
		return rplComponent.Id();
	}
	
	//------------------------------------------------------------------------------------------------
	void RecordShot(vector from, vector direction)
	{
		if (!m_bRecording || m_aPendingShots.Count() >= MAX_SHOTS_PER_FRAME)
			return;
		
		GRAD_OTF_ShotSnapshot shot = new GRAD_OTF_ShotSnapshot();
		shot.m_vFrom = from;
		shot.m_vTo = from + direction * SHOT_LENGTH;
		m_aPendingShots.Insert(shot);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Called by GRAD_OTF_ExplosiveTracker for every grenade, rocket and shell in the world
	void TrackExplosive(IEntity entity)
	{
		EntityPrefabData prefabData = entity.GetPrefabData();
		if (!prefabData)
			return;
		
		string prefab = prefabData.GetPrefabName();
		GRAD_OTF_EExplosiveKind kind;
		if (GRAD_OTF_ExplosiveCatalog.Classify(prefab, kind))
			m_aTrackedExplosives.Insert(new GRAD_OTF_TrackedExplosive(entity, prefab, kind));
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ExplosiveTick()
	{
		m_iExplosiveTick++;
		bool updateCarried = m_iExplosiveTick % EXPLOSIVE_CARRIED_TICKS == 0;
		float now = GetTime();
		
		for (int i = m_aTrackedExplosives.Count() - 1; i >= 0; i--)
		{
			GRAD_OTF_TrackedExplosive explosive = m_aTrackedExplosives[i];
			if (!updateCarried && !explosive.IsLoose())
				continue;
			
			if (!explosive.Update(this, now))
				m_aTrackedExplosives.Remove(i);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! \return the event, null when nothing is recorded at the moment
	GRAD_OTF_ExplosiveEvent RecordExplosive(GRAD_OTF_EExplosiveKind kind, vector position, vector endPosition, float startTime, float endTime, int color)
	{
		if (!m_bRecording)
			return null;
		
		// there can be two entities for one thrown grenade
		foreach (GRAD_OTF_ExplosiveEvent existing : m_Recording.m_aExplosives)
		{
			if (existing.m_eKind == kind && Math.AbsFloat(existing.m_fStartTime - startTime) < DEDUPE_SECONDS && vector.Distance(existing.m_vPosition, position) < DEDUPE_METERS)
				return existing;
		}
		
		GRAD_OTF_ExplosiveEvent explosive = new GRAD_OTF_ExplosiveEvent();
		explosive.m_eKind = kind;
		explosive.m_vPosition = position;
		explosive.m_vEndPosition = endPosition;
		explosive.m_fStartTime = startTime;
		explosive.m_fEndTime = endTime;
		explosive.m_iColor = color;
		m_Recording.m_aExplosives.Insert(explosive);
		
		return explosive;
	}
	
	//------------------------------------------------------------------------------------------------
	// SENDING (server)
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! Server: stop recording and play the round back for everybody. Ends the round afterwards.
	//! \return false if there is nothing to play, the caller has to end the round then
	bool StartReplayForAll()
	{
		m_bRecording = false;
		
		if (!Replication.IsServer() || !m_Recording || m_Recording.m_aFrames.Count() < 2)
			return false;
		
		m_Recording.m_fStartTime = m_Recording.m_aFrames[0].m_fTime;
		m_Recording.m_fDuration = m_Recording.m_aFrames[m_Recording.m_aFrames.Count() - 1].m_fTime - m_Recording.m_fStartTime;
		m_Recording.m_fSpeed = Math.Max(1, m_Recording.m_fDuration / m_fMaxPlaybackDuration);
		
		Print(string.Format("OTF Replay - %1 frames, %2 explosives, %3 s, speed x%4", m_Recording.m_aFrames.Count(), m_Recording.m_aExplosives.Count(), m_Recording.m_fDuration, m_Recording.m_fSpeed), LogLevel.NORMAL);
		
		MoveEverybodyToSpectator();
		
		m_aPackets.Clear();
		m_mTransfers.Clear();
		m_bReplayRunning = true;
		m_bBeginScheduled = false;
		m_fBeginTime = 0;
		
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			StartTransfer(playerId);
		}
		
		GetGame().GetCallqueue().CallLater(StartSending, SPECTATOR_DELAY, false);
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Same way the lobby handles killed players. The slot stays theirs, so the end screen knows their side.
	protected void MoveEverybodyToSpectator()
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (!slottingManager || !gamemode)
			return;
		
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		
		foreach (int playerId : playerIds)
		{
			if (!GRAD_OTF_Utils.GetLivingCharacter(playerId))
				continue;
			
			int slotId = slottingManager.GetPlayerSlotID(playerId);
			if (slotId != -1)
				slottingManager.UpdateSlotDeathState(slotId, true);
			
			gamemode.QueuePlayerInitialization(playerId);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! Server: send the replay to a player, from the beginning if they had a part of it already
	void StartTransfer(int playerId)
	{
		SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
		if (!m_bReplayRunning || !playerController)
			return;
		
		m_mTransfers.Set(playerId, 0);
		playerController.OTF_PrepareReplay(m_Recording.m_fStartTime, m_Recording.m_fDuration, m_Recording.m_fSpeed);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void StartSending()
	{
		// goes on during the playback, for late joiners
		GetGame().GetCallqueue().CallLater(SendTick, PACKET_DELAY, true);
	}
	
	//------------------------------------------------------------------------------------------------
	//! The next packet for everybody who doesn't have the whole replay yet
	protected void SendTick()
	{
		int packetCount = GetPacketCount();
		bool allSent = true;
		
		array<int> playerIds = {};
		foreach (int playerId, int nextPacket : m_mTransfers)
		{
			playerIds.Insert(playerId);
		}
		
		foreach (int playerId : playerIds)
		{
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (!playerController)
			{
				m_mTransfers.Remove(playerId); // disconnected
				continue;
			}
			
			int next = m_mTransfers.Get(playerId);
			if (next < packetCount)
			{
				float progress = (next + 1) / (float)packetCount;
				playerController.OTF_SendReplayPacket(GetPacket(next), progress);
				next++;
				m_mTransfers.Set(playerId, next);
			}
			
			if (next < packetCount)
			{
				allSent = false;
			}
			else if (m_fBeginTime > 0)
			{
				playerController.OTF_BeginReplay(GetTime() - m_fBeginTime);
				m_mTransfers.Remove(playerId);
			}
		}
		
		if (allSent && !m_bBeginScheduled)
		{
			m_bBeginScheduled = true;
			GetGame().GetCallqueue().CallLater(BeginPlaybackForAll, PLAYBACK_START_DELAY, false);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! The last packet has the explosives, all others have frames
	protected int GetPacketCount()
	{
		int frameCount = m_Recording.m_aFrames.Count();
		return (frameCount + FRAMES_PER_PACKET - 1) / FRAMES_PER_PACKET + 1;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Packets are created when the first player needs them
	protected GRAD_OTF_ReplayPacket GetPacket(int index)
	{
		while (m_aPackets.Count() <= index)
		{
			GRAD_OTF_ReplayPacket packet = new GRAD_OTF_ReplayPacket();
			int start = m_aPackets.Count() * FRAMES_PER_PACKET;
			int end = Math.Min(start + FRAMES_PER_PACKET, m_Recording.m_aFrames.Count());
			
			for (int i = start; i < end; i++)
			{
				packet.AddFrame(m_Recording.m_aFrames[i]);
			}
			
			if (m_aPackets.Count() == GetPacketCount() - 1)
			{
				foreach (GRAD_OTF_ExplosiveEvent explosive : m_Recording.m_aExplosives)
				{
					packet.AddExplosive(explosive);
				}
			}
			
			m_aPackets.Insert(packet);
		}
		
		return m_aPackets[index];
	}
	
	//------------------------------------------------------------------------------------------------
	protected void BeginPlaybackForAll()
	{
		// SendTick lets everybody start who has the whole replay
		m_fBeginTime = GetTime();
		
		float seconds = m_Recording.m_fDuration / m_Recording.m_fSpeed + PLAYBACK_END_MARGIN;
		GetGame().GetCallqueue().CallLater(FinishReplay, seconds * 1000, false);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void FinishReplay()
	{
		m_bReplayRunning = false;
		GetGame().GetCallqueue().Remove(SendTick);
		m_mTransfers.Clear();
		m_aPackets.Clear();
		
		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			SCR_PlayerController playerController = GRAD_OTF_Utils.GetPlayerController(playerId);
			if (playerController)
				playerController.OTF_CloseReplay();
		}
		
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (otfManager)
			GetGame().GetCallqueue().CallLater(otfManager.EndRound, 1000, false);
	}
	
	//------------------------------------------------------------------------------------------------
	// RECEIVING (every player)
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	void PrepareReplay(float startTime, float duration, float speed)
	{
		m_Data = new GRAD_OTF_ReplayData();
		m_Data.m_fStartTime = startTime;
		m_Data.m_fDuration = duration;
		m_Data.m_fSpeed = speed;
		
		LeaveSlottingMenu();
		ShowLoading(0);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Somebody without a slot may be looking at the slots, the replay is shown in the spectator menu
	protected void LeaveSlottingMenu()
	{
		MenuManager menuManager = GetGame().GetMenuManager();
		if (!menuManager.FindMenuByPreset(ChimeraMenuPreset.COA_SlottingMenu))
			return;
		
		menuManager.CloseMenuByPreset(ChimeraMenuPreset.COA_SlottingMenu);
		
		if (COA_EntityHelper.IsSpectator(SCR_PlayerController.GetLocalMainEntity()) && !menuManager.FindMenuByPreset(ChimeraMenuPreset.COA_SpectatorMenu))
			menuManager.OpenMenu(ChimeraMenuPreset.COA_SpectatorMenu);
	}
	
	//------------------------------------------------------------------------------------------------
	void ReceiveProgress(float progress)
	{
		if (m_Data)
			ShowLoading(progress);
	}
	
	//------------------------------------------------------------------------------------------------
	void ReceivePlayers(array<float> times, array<int> playerIds, array<string> sides, array<vector> positions, array<float> yaws, array<int> alive, array<string> roles, array<RplId> vehicleIds)
	{
		if (!m_Data)
			return;
		
		foreach (int i, float time : times)
		{
			GRAD_OTF_PlayerSnapshot snapshot = new GRAD_OTF_PlayerSnapshot();
			snapshot.m_iPlayerId = playerIds[i];
			snapshot.m_sSide = sides[i];
			snapshot.m_vPosition = positions[i];
			snapshot.m_fYaw = yaws[i];
			snapshot.m_bAlive = alive[i] != 0;
			snapshot.m_sRole = roles[i];
			snapshot.m_VehicleId = vehicleIds[i];
			m_Data.GetOrAddFrame(time).m_aPlayers.Insert(snapshot);
		}
	}	
	//------------------------------------------------------------------------------------------------
	void ReceiveVehicles(array<float> times, array<RplId> vehicleIds, array<string> prefabs, array<string> sides, array<vector> positions, array<float> yaws)
	{
		if (!m_Data)
			return;
		
		foreach (int i, float time : times)
		{
			GRAD_OTF_VehicleSnapshot snapshot = new GRAD_OTF_VehicleSnapshot();
			snapshot.m_VehicleId = vehicleIds[i];
			snapshot.m_sPrefab = prefabs[i];
			snapshot.m_sSide = sides[i];
			snapshot.m_vPosition = positions[i];
			snapshot.m_fYaw = yaws[i];
			m_Data.GetOrAddFrame(time).m_aVehicles.Insert(snapshot);
		}
	}	
	//------------------------------------------------------------------------------------------------
	void ReceiveShots(array<float> times, array<vector> from, array<vector> to)
	{
		if (!m_Data)
			return;
		
		foreach (int i, float time : times)
		{
			GRAD_OTF_ShotSnapshot snapshot = new GRAD_OTF_ShotSnapshot();
			snapshot.m_vFrom = from[i];
			snapshot.m_vTo = to[i];
			m_Data.GetOrAddFrame(time).m_aShots.Insert(snapshot);
		}
	}	
	//------------------------------------------------------------------------------------------------
	void ReceiveExplosives(array<int> kinds, array<vector> positions, array<vector> endPositions, array<float> startTimes, array<float> endTimes, array<int> colors)
	{
		if (!m_Data)
			return;
		
		foreach (int i, int kind : kinds)
		{
			GRAD_OTF_ExplosiveEvent explosive = new GRAD_OTF_ExplosiveEvent();
			explosive.m_eKind = kind;
			explosive.m_vPosition = positions[i];
			explosive.m_vEndPosition = endPositions[i];
			explosive.m_fStartTime = startTimes[i];
			explosive.m_fEndTime = endTimes[i];
			explosive.m_iColor = colors[i];
			m_Data.m_aExplosives.Insert(explosive);
		}
	}	
	//------------------------------------------------------------------------------------------------
	// PLAYBACK (everybody with a screen)
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! \param[in] elapsed seconds since the others started watching
	void BeginPlayback(float elapsed)
	{
		m_fBeginOffset = elapsed;
		
		if (m_Data && !m_Data.m_aFrames.IsEmpty())
			OpenReplayMap(0);
		else
			HideLoading();
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OpenReplayMap(int attempt)
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		COA_SpectatorMenu spectatorMenu = COA_SpectatorMenu.OTF_GetInstance();
		
		if (spectatorMenu && spectatorMenu.OTF_OpenMapWithConfig(MAP_CONFIG))
		{
			StartPlayback();
			return;
		}
		
		if (attempt < MENU_WAIT_ATTEMPTS)
		{
			GetGame().GetCallqueue().CallLater(OpenReplayMap, 200, false, attempt + 1);
			return;
		}
		
		if (!mapEntity)
		{
			Print("OTF Replay - No map entity, can't show the replay", LogLevel.ERROR);
			HideLoading();
			return;
		}
		
		// no spectator menu, e.g. for somebody in the game master interface
		if (mapEntity.IsOpen())
			mapEntity.CloseMap();
		
		m_wMapRoot = GetGame().GetWorkspace().CreateWidgets(MAP_LAYOUT);
		OpenMapInFrame(mapEntity, MAP_CONFIG, m_wMapRoot);
		StartPlayback();
	}
	
	//------------------------------------------------------------------------------------------------
	static void OpenMapInFrame(notnull SCR_MapEntity mapEntity, ResourceName configName, Widget frame)
	{
		mapEntity.OTF_ForgetLastConfig();
		
		MapConfiguration mapConfig = mapEntity.SetupMapConfig(EMapEntityMode.FULLSCREEN, configName, frame);
		if (mapConfig)
			mapEntity.OpenMap(mapConfig);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void StartPlayback()
	{
		HideLoading();
		
		m_fPlaybackStart = GetTime() - m_fBeginOffset;
		m_fPlaybackTime = 0;
		m_iCurrentFrame = 0;
		m_bPlaying = true;
		
		GetGame().GetCallqueue().Remove(UpdatePlayback);
		GetGame().GetCallqueue().CallLater(UpdatePlayback, PLAYBACK_INTERVAL, true);
		
		// the map needs a few frames until it can be moved
		GetGame().GetCallqueue().CallLater(FocusMap, 500, false);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Show the whole area in which players were during the round
	protected void FocusMap()
	{
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		if (!m_bPlaying || !mapEntity || !mapEntity.IsOpen() || !mapEntity.GetMapWidget())
			return;
		
		vector min = "1000000 0 1000000";
		vector max = "0 0 0";
		foreach (GRAD_OTF_ReplayFrame frame : m_Data.m_aFrames)
		{
			foreach (GRAD_OTF_PlayerSnapshot player : frame.m_aPlayers)
			{
				min[0] = Math.Min(min[0], player.m_vPosition[0]);
				min[2] = Math.Min(min[2], player.m_vPosition[2]);
				max[0] = Math.Max(max[0], player.m_vPosition[0]);
				max[2] = Math.Max(max[2], player.m_vPosition[2]);
			}
		}
		
		if (max[0] < min[0])
			return;
		
		float width, height;
		mapEntity.GetMapWidget().GetScreenSize(width, height);
		float zoom = Math.Min(width / (max[0] - min[0] + 2 * FOCUS_MARGIN), height / (max[2] - min[2] + 2 * FOCUS_MARGIN));
		mapEntity.ZoomPanSmooth(zoom, (min[0] + max[0]) / 2, (min[2] + max[2]) / 2, 0.5);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void UpdatePlayback()
	{
		// an admin ended the mission during the replay
		COA_Gamemode gamemode = COA_Gamemode.GetInstance();
		if (!m_Data || (gamemode && gamemode.m_GamemodeState != COA_EGamemodeState.GAME))
		{
			CloseReplay();
			return;
		}
		
		// stays on the last frame until the server closes the replay
		m_fPlaybackTime = Math.Min((GetTime() - m_fPlaybackStart) * m_Data.m_fSpeed, m_Data.m_fDuration);
		
		while (m_iCurrentFrame + 1 < m_Data.m_aFrames.Count() && m_Data.m_aFrames[m_iCurrentFrame + 1].m_fTime - m_Data.m_fStartTime <= m_fPlaybackTime)
		{
			m_iCurrentFrame++;
		}
	}
	
	//------------------------------------------------------------------------------------------------
	void CloseReplay()
	{
		HideLoading();
		m_Data = null;
		
		GetGame().GetCallqueue().Remove(OpenReplayMap);
		GetGame().GetCallqueue().Remove(UpdatePlayback);
		GetGame().GetCallqueue().Remove(FocusMap);
		
		if (!m_bPlaying)
			return;
		
		m_bPlaying = false;
		
		// The map has to be closed before its frame disappears, otherwise its modules work on deleted widgets
		SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
		COA_SpectatorMenu spectatorMenu = COA_SpectatorMenu.OTF_GetInstance();
		if (mapEntity && mapEntity.IsOpen())
		{
			if (spectatorMenu && !m_wMapRoot)
				spectatorMenu.CloseMap();
			else
				mapEntity.CloseMap();
		}
		
		if (mapEntity)
			mapEntity.OTF_ForgetLastConfig();
		
		if (m_wMapRoot)
			m_wMapRoot.RemoveFromHierarchy();
		
		m_wMapRoot = null;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void ShowLoading(float progress)
	{
		if (!m_wLoading)
			m_wLoading = GetGame().GetWorkspace().CreateWidgets(LOADING_LAYOUT);
		
		if (!m_wLoading)
			return;
		
		m_wLoading.SetZOrder(1000);
		
		TextWidget text = TextWidget.Cast(m_wLoading.FindAnyWidget("Text0"));
		if (text)
			text.SetText(string.Format("Loading replay... %1 %%", Math.Round(progress * 100)));
		
		Widget bar = m_wLoading.FindAnyWidget("ProgressFill");
		if (bar)
			FrameSlot.SetAnchorMax(bar, 0.3 + 0.4 * progress, 0);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void HideLoading()
	{
		if (m_wLoading)
			m_wLoading.RemoveFromHierarchy();
		
		m_wLoading = null;
	}
	
	//------------------------------------------------------------------------------------------------
	// FOR THE MAP LAYER
	//------------------------------------------------------------------------------------------------
	
	//------------------------------------------------------------------------------------------------
	//! \return null when nothing is played back
	GRAD_OTF_ReplayFrame GetCurrentFrame()
	{
		if (!m_bPlaying || !m_Data || !m_Data.m_aFrames.IsIndexValid(m_iCurrentFrame))
			return null;
		
		return m_Data.m_aFrames[m_iCurrentFrame];
	}
	
	//------------------------------------------------------------------------------------------------
	GRAD_OTF_ReplayData GetData()
	{
		return m_Data;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Seconds since the start of the recording
	float GetPlaybackTime()
	{
		return m_fPlaybackTime;
	}
}
