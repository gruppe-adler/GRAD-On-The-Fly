[ComponentEditorProps(category: "Gruppe Adler/On The Fly", description: "Attach to the barrel to enable/disable smoke.")]
class GRAD_BarrelSmokeComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! The smoke state is decided on the server and replicated, so late joiners see the smoke as well
class GRAD_BarrelSmokeComponent : ScriptComponent
{
	[Attribute(defvalue: "", uiwidget: UIWidgets.ResourceNamePicker, desc: "Smoke effect", params: "ptc", precision: 3, category: "On The Fly")]
	protected ResourceName m_sSmokeParticle;
	
	protected ParticleEffectEntity m_pSmokeParticle;
	
	[RplProp(onRplName: "UpdateSmokeEffect")]
	protected bool m_bIsSmoking;
	
	//------------------------------------------------------------------------------------------------
	//! Server only
	void SetSmoking(bool smoking)
	{
		if (!Replication.IsServer() || m_bIsSmoking == smoking)
			return;
		
		m_bIsSmoking = smoking;
		Replication.BumpMe();
		
		UpdateSmokeEffect(); // the replication callback only runs on clients
	}
	
	//------------------------------------------------------------------------------------------------
	bool IsSmoking()
	{
		return m_bIsSmoking;
	}
	
	//------------------------------------------------------------------------------------------------
	protected void UpdateSmokeEffect()
	{
		if (System.IsConsoleApp())
			return;
		
		if (!m_bIsSmoking)
		{
			if (m_pSmokeParticle)
				m_pSmokeParticle.StopEmission();
			
			return;
		}
		
		if (m_pSmokeParticle)
		{
			m_pSmokeParticle.Play();
			return;
		}
		
		ParticleEffectEntitySpawnParams spawnParams = new ParticleEffectEntitySpawnParams();
		spawnParams.TargetWorld = GetOwner().GetWorld();
		spawnParams.Parent = GetOwner();
		Math3D.MatrixIdentity4(spawnParams.Transform);
		spawnParams.Transform[3] = "0.0 0.7 0.0";
		m_pSmokeParticle = ParticleEffectEntity.SpawnParticleEffect(m_sSmokeParticle, spawnParams);
	}
}
