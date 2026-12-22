//------------------------------------------------------------------------------------------------
modded class SCR_MapEntity
{
	//------------------------------------------------------------------------------------------------
	//! SetupMapConfig ignores the given config when the last map had the same mode. Without this the replay
	//! would get the config of the map that was open before, and the next map the one of the replay.
	void OTF_ForgetLastConfig()
	{
		m_eLastMapMode = -1;
	}
}
