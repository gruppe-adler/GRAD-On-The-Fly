//! BLUFOR starts the smoke to capture the barrel, stopping it resets the capture
class GRAD_ToggleSmokeUserAction : ScriptedUserAction
{
	protected GRAD_BarrelSmokeComponent m_BarrelSmokeComponent;
	
	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_BarrelSmokeComponent = GRAD_BarrelSmokeComponent.Cast(pOwnerEntity.FindComponent(GRAD_BarrelSmokeComponent));
		
		if (!m_BarrelSmokeComponent)
			Print("OTF - No Barrel Smoke Component", LogLevel.ERROR);
	}
	
	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!m_BarrelSmokeComponent || GRAD_OTF_Utils.GetPhase() != EOnTheFlyPhase.GAME)
			return false;
		
		if (m_BarrelSmokeComponent.IsSmoking())
			return true;
		
		// OPFOR would start the capture for the enemy
		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		if (GRAD_OTF_Utils.GetPlayerSide(playerId) != GRAD_OTF_Utils.SIDE_BLUFOR)
		{
			SetCannotPerformReason("BLUFOR only");
			return false;
		}
		
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (m_BarrelSmokeComponent)
			m_BarrelSmokeComponent.SetSmoking(!m_BarrelSmokeComponent.IsSmoking());
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (m_BarrelSmokeComponent && m_BarrelSmokeComponent.IsSmoking())
			outName = "Disable Smoke";
		else
			outName = "Enable Smoke";
		
		return true;
	}
}
