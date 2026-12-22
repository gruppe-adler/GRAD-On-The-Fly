class GRAD_CheckBalanceUserAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{	
		return true;
	}
	
	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------	
	override bool CanBroadcastScript()
	{
		return false;
	};
	
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(pUserEntity.FindComponent(SCR_InventoryStorageManagerComponent));
		
		if (!inventory)
			return;
		
		int totalCurrency = ADM_CurrencyComponent.FindTotalCurrencyInInventory(inventory);
		
		string title = "On The Fly";
		string message = string.Format("You have a total amount of %1$ in your wallet.", totalCurrency);
		int duration = 5;
		bool isSilent = false;
		
		SCR_HintManagerComponent.ShowCustomHint(message, title, duration, isSilent);
	}
}