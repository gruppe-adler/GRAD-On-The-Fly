modded class ADM_ShopUI: ChimeraMenuBase
{
	protected TextWidget m_wBalance;
	
	//------------------------------------------------------------------------------------------------
	protected void UpdateBalance()
	{
		IEntity entity = SCR_PlayerController.GetLocalControlledEntity();
		if (!m_wBalance || !entity)
			return;
		
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(entity.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return;
		
		m_wBalance.SetText(string.Format("Balance %1 $", ADM_CurrencyComponent.FindTotalCurrencyInInventory(inventory)));
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnMenuInit()
	{
		super.OnMenuInit();

		m_wBalance = TextWidget.Cast(m_wRoot.FindAnyWidget("Balance"));
		
		if (!m_wBalance)
		{
			Print("OTF - Couldn't find m_wBalance widget!", LogLevel.ERROR);
			return;
		}
		
		UpdateBalance();
		GetGame().GetCallqueue().CallLater(UpdateBalance, 500, true);
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();
		
		GetGame().GetCallqueue().Remove(UpdateBalance);
	}
}
