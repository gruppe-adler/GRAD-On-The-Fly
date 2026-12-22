//------------------------------------------------------------------------------------------------
class GRAD_OpforShopAction : ADM_ShopAction
{
	protected static const int OPEN_DURATION = 5 * 60; //!< seconds of the GAME phase
	
	//------------------------------------------------------------------------------------------------
	protected bool IsShopOpen()
	{
		EOnTheFlyPhase phase = GRAD_OTF_Utils.GetPhase();
		if (phase < EOnTheFlyPhase.OPFOR || phase > EOnTheFlyPhase.GAME)
			return false;
		
		return GRAD_OTF_Utils.IsWithinGameTime(OPEN_DURATION);
	}
	
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return super.CanBeShownScript(user) && IsShopOpen();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return super.CanBePerformedScript(user) && IsShopOpen();
	}
}
