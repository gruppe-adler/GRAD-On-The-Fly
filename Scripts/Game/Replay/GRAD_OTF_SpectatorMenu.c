//------------------------------------------------------------------------------------------------
//! Lets the replay use the map frame of the lobby's spectator menu
modded class COA_SpectatorMenu
{
	protected static COA_SpectatorMenu s_OTFInstance;
	
	//------------------------------------------------------------------------------------------------
	static COA_SpectatorMenu OTF_GetInstance()
	{
		return s_OTFInstance;
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnMenuInit()
	{
		super.OnMenuInit();
		s_OTFInstance = this;
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		if (s_OTFInstance == this)
			s_OTFInstance = null;
		
		super.OnMenuClose();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Same as OpenMap, but with the given config instead of the one of the gamemode
	//! \return false if the menu is not ready yet
	bool OTF_OpenMapWithConfig(ResourceName mapConfig)
	{
		if (!m_MapEntity || !m_wMapFrame)
			return false;
		
		if (m_MapEntity.IsOpen())
			m_MapEntity.CloseMap();
		
		SCR_ManualCamera camera = SCR_ManualCamera.Cast(GetGame().GetCameraManager().CurrentCamera());
		if (camera)
			camera.SetInputEnabled(false);
		
		m_wMapFrame.SetVisible(true);
		SCR_WidgetHelper.RemoveAllChildren(m_wMapFrame.FindAnyWidget("ToolMenuHoriz"));
		
		GRAD_OTF_ReplayManager.OpenMapInFrame(m_MapEntity, mapConfig, m_wMapFrame);
		return true;
	}
}
