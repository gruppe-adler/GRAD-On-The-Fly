[ComponentEditorProps(category: "Gruppe Adler/Replay", description: "Attach to grenades, rockets and shells. Shows them in the replay.")]
class GRAD_OTF_ExplosiveTrackerClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! Only announces its entity. The replay manager watches it from there, because the interesting moment is
//! when the entity is gone - and this component with it.
class GRAD_OTF_ExplosiveTracker : ScriptComponent
{
	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		
		if (!GetGame().InPlayMode() || !Replication.IsServer())
			return;
		
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.TrackExplosive(owner);
	}
}

//------------------------------------------------------------------------------------------------
//! Follows one grenade, rocket or shell on the server
class GRAD_OTF_TrackedExplosive : Managed
{
	protected static const float REST_DISTANCE = 0.05;	//!< slower than this between two updates counts as lying still
	protected static const float MIN_FLIGHT_DISTANCE = 5;
	protected static const float MIN_THROW_DISTANCE = 2.5;	//!< less than this is a grenade that was only dropped
	protected static const float HE_FLASH_DURATION = 2;
	
	protected IEntity m_Entity;
	protected string m_sPrefab;
	protected GRAD_OTF_EExplosiveKind m_eKind;
	
	protected bool m_bLoose; //!< out in the world, not in an inventory, launcher or mortar
	protected vector m_vStartPos;
	protected vector m_vLastPos;
	protected float m_fStartTime;
	
	protected GRAD_OTF_ExplosiveEvent m_Event; //!< owned by the replay data
	
	//------------------------------------------------------------------------------------------------
	void GRAD_OTF_TrackedExplosive(IEntity entity, string prefab, GRAD_OTF_EExplosiveKind kind)
	{
		m_Entity = entity;
		m_sPrefab = prefab;
		m_eKind = kind;
	}
	
	//------------------------------------------------------------------------------------------------
	bool IsLoose()
	{
		return m_bLoose;
	}
	
	//------------------------------------------------------------------------------------------------
	//! \return false when there is nothing left to watch
	bool Update(GRAD_OTF_ReplayManager manager, float now)
	{
		if (!m_Entity)
		{
			OnEntityGone(manager, now);
			return false;
		}
		
		if (m_Entity.GetParent())
		{
			m_bLoose = false;
			return true;
		}
		
		vector position = m_Entity.GetOrigin();
		
		if (!m_bLoose)
		{
			m_bLoose = true;
			m_vStartPos = position;
			m_vLastPos = position;
			m_fStartTime = now;
			return true;
		}
		
		bool atRest = vector.Distance(position, m_vLastPos) < REST_DISTANCE && vector.Distance(position, m_vStartPos) > MIN_THROW_DISTANCE;
		m_vLastPos = position;
		
		// The cloud forms where the grenade comes to rest. The event stays null as long as nothing is
		// recorded, so smoke that was thrown earlier appears as soon as the recording starts.
		if (m_eKind == GRAD_OTF_EExplosiveKind.SMOKE && atRest && !m_Event)
			m_Event = manager.RecordExplosive(m_eKind, position, position, now, now + GRAD_OTF_ExplosiveCatalog.SMOKE_DURATION, GRAD_OTF_ExplosiveCatalog.GetSmokeColor(m_sPrefab));
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnEntityGone(GRAD_OTF_ReplayManager manager, float now)
	{
		if (m_Event)
		{
			m_Event.m_fEndTime = now;
			return;
		}
		
		// used up or deleted in an inventory, or never moved
		if (!m_bLoose || vector.Distance(m_vStartPos, m_vLastPos) < MIN_FLIGHT_DISTANCE)
			return;
		
		switch (m_eKind)
		{
			case GRAD_OTF_EExplosiveKind.AT:
				manager.RecordExplosive(m_eKind, m_vStartPos, m_vLastPos, m_fStartTime, now, 0);
				break;
			
			case GRAD_OTF_EExplosiveKind.HE:
				manager.RecordExplosive(m_eKind, m_vLastPos, m_vLastPos, now, now + HE_FLASH_DURATION, 0);
				break;
			
			// smoke shells vanish on impact, the cloud stays
			case GRAD_OTF_EExplosiveKind.SMOKE:
				manager.RecordExplosive(m_eKind, m_vLastPos, m_vLastPos, now, now + GRAD_OTF_ExplosiveCatalog.SMOKE_DURATION, GRAD_OTF_ExplosiveCatalog.GetSmokeColor(m_sPrefab));
				break;
		}
	}
}
