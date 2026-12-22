class GRAD_FinishOpforPhaseUserAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (GRAD_OTF_Utils.GetPhase() != EOnTheFlyPhase.OPFOR)
			return false;
		
		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
		if (GRAD_OTF_Utils.GetPlayerSide(playerId) != GRAD_OTF_Utils.SIDE_OPFOR || !GRAD_OTF_Utils.IsCommander(playerId))
		{
			SetCannotPerformReason("OPFOR commander only");
			return false;
		}
		
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer())
			return;
		
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (otfManager)
			otfManager.FinishOpforPhase();
	}
}
