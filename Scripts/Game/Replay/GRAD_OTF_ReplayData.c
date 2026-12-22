//------------------------------------------------------------------------------------------------
// Replay data, ported from Breaking Contact. All times are world time in seconds.
//------------------------------------------------------------------------------------------------

enum GRAD_OTF_EExplosiveKind
{
	SMOKE,	//!< lingering coloured cloud
	HE,		//!< point detonation, brief flash
	AT		//!< launch -> impact, animated projectile
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_PlayerSnapshot : Managed
{
	int m_iPlayerId;
	string m_sSide;
	vector m_vPosition;
	float m_fYaw;
	bool m_bAlive;
	string m_sRole;		//!< icon name, see GRAD_OTF_ReplayMapLayer
	RplId m_VehicleId;	//!< invalid when on foot
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_VehicleSnapshot : Managed
{
	RplId m_VehicleId;
	string m_sPrefab;
	string m_sSide;		//!< side of the occupants, SIDE_NONE when empty
	vector m_vPosition;
	float m_fYaw;
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_ShotSnapshot : Managed
{
	vector m_vFrom;
	vector m_vTo;
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_ReplayFrame : Managed
{
	float m_fTime;
	ref array<ref GRAD_OTF_PlayerSnapshot> m_aPlayers = {};
	ref array<ref GRAD_OTF_VehicleSnapshot> m_aVehicles = {};
	ref array<ref GRAD_OTF_ShotSnapshot> m_aShots = {};
}

//------------------------------------------------------------------------------------------------
//! Not part of the frames: a rocket's whole flight fits between two of them. Recorded once with
//! absolute times instead, the map layer interpolates against the playback clock.
class GRAD_OTF_ExplosiveEvent : Managed
{
	GRAD_OTF_EExplosiveKind m_eKind;
	vector m_vPosition;		//!< cloud, detonation or launch point
	vector m_vEndPosition;	//!< AT: impact point
	float m_fStartTime;
	float m_fEndTime;		//!< SMOKE: cloud is gone, AT: impact
	int m_iColor;			//!< ARGB, SMOKE only
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_ReplayData : Managed
{
	ref array<ref GRAD_OTF_ReplayFrame> m_aFrames = {};
	ref array<ref GRAD_OTF_ExplosiveEvent> m_aExplosives = {};
	
	float m_fStartTime;
	float m_fDuration;
	float m_fSpeed = 1;
	
	//------------------------------------------------------------------------------------------------
	//! Frames arrive in chronological order, so the wanted one is the last one or new
	GRAD_OTF_ReplayFrame GetOrAddFrame(float time)
	{
		for (int i = m_aFrames.Count() - 1; i >= 0; i--)
		{
			if (m_aFrames[i].m_fTime == time)
				return m_aFrames[i];
			
			if (m_aFrames[i].m_fTime < time)
				break;
		}
		
		GRAD_OTF_ReplayFrame frame = new GRAD_OTF_ReplayFrame();
		frame.m_fTime = time;
		m_aFrames.Insert(frame);
		return frame;
	}
}

//------------------------------------------------------------------------------------------------
//! Maps explosive prefabs to their replay category and colour. The colour can't be read from the prefab,
//! there it is only a material.
class GRAD_OTF_ExplosiveCatalog
{
	static const float SMOKE_DURATION = 60; //!< used until the real end is known
	
	//------------------------------------------------------------------------------------------------
	//! \return false if the prefab is not shown in the replay
	static bool Classify(string prefab, out GRAD_OTF_EExplosiveKind kind)
	{
		prefab.ToLower();
		
		if (prefab.IsEmpty() || prefab.Contains("illum") || prefab.Contains("flare"))
			return false;
		
		if (prefab.Contains("smoke"))
		{
			kind = GRAD_OTF_EExplosiveKind.SMOKE;
			return true;
		}
		
		// before the grenades, some launcher rounds carry "grenade" in their name
		if (prefab.Contains("rocket"))
		{
			kind = GRAD_OTF_EExplosiveKind.AT;
			return true;
		}
		
		if (prefab.Contains("grenade") || prefab.Contains("shell"))
		{
			kind = GRAD_OTF_EExplosiveKind.HE;
			return true;
		}
		
		return false;
	}
	
	//------------------------------------------------------------------------------------------------
	static int GetSmokeColor(string prefab)
	{
		prefab.ToLower();
		
		if (prefab.Contains("green"))
			return 0xFF3FBF5F;
		
		if (prefab.Contains("violet") || prefab.Contains("purple"))
			return 0xFFA050C8;
		
		if (prefab.Contains("red"))
			return 0xFFD03030;
		
		if (prefab.Contains("yellow") || prefab.Contains("rdg2"))
			return 0xFFE08030;
		
		return 0xFFE8E8E8;
	}
}
