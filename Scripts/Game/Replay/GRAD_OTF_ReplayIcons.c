//------------------------------------------------------------------------------------------------
//! Icons of the replay map
class GRAD_OTF_ReplayIcons
{
	protected static ref map<string, ResourceName> s_mIcons;
	
	//------------------------------------------------------------------------------------------------
	static ResourceName GetRoleIcon(string role, string side)
	{
		return Get("man_" + role, side, "man_rifleman");
	}
	
	//------------------------------------------------------------------------------------------------
	//! \param side SIDE_NONE for an empty vehicle
	static ResourceName GetVehicleIcon(string prefab, string side)
	{
		return Get(GetVehicleName(prefab), side, "m998");
	}
	
	//------------------------------------------------------------------------------------------------
	protected static ResourceName Get(string name, string side, string fallback)
	{
		if (!s_mIcons)
			Init();
		
		string suffix = "_empty";
		if (side == GRAD_OTF_Utils.SIDE_BLUFOR)
			suffix = "_blufor";
		else if (side == GRAD_OTF_Utils.SIDE_OPFOR)
			suffix = "_opfor";
		
		ResourceName icon;
		if (!s_mIcons.Find(name + suffix, icon))
			s_mIcons.Find(fallback + suffix, icon);
		
		return icon;
	}
	
	//------------------------------------------------------------------------------------------------
	protected static string GetVehicleName(string prefab)
	{
		prefab.ToLower();
		
		if (prefab.Contains("m151a2"))
		{
			if (prefab.Contains("canvas_roof"))
				return "m151a2";
			
			return "m151a2_open";
		}
		
		if (prefab.Contains("m923a1"))
			return "m923a1";
		
		// folder of all HMMWV variants
		if (prefab.Contains("/m998/"))
		{
			if (prefab.Contains("m2hb"))
				return "m998_m2hb";
			
			if (prefab.Contains("m1025") || prefab.Contains("covered") || prefab.Contains("ambulance"))
				return "m998";
			
			return "m998_open";
		}
		
		if (prefab.Contains("uaz469"))
		{
			if (prefab.Contains("pkm"))
				return "uaz469_pkm";
			
			if (prefab.Contains("uncovered"))
				return "uaz469_open";
			
			return "uaz469";
		}
		
		if (prefab.Contains("uaz452"))
			return "uaz452";
		
		if (prefab.Contains("ural4320"))
		{
			if (prefab.Contains("command"))
				return "ural_command";
			
			if (prefab.Contains("transport") && !prefab.Contains("covered"))
				return "ural_open";
			
			return "ural";
		}
		
		if (prefab.Contains("btr70"))
			return "btr70";
		
		if (prefab.Contains("brdm"))
			return "brdm";
		
		if (prefab.Contains("lav25"))
			return "lav";
		
		if (prefab.Contains("s105"))
			return "s105";
		
		if (prefab.Contains("s1203"))
			return "s1203";
		
		if (prefab.Contains("/helicopters/"))
			return "uh1h";
		
		return "m998";
	}
	
	//------------------------------------------------------------------------------------------------
	protected static void Init()
	{
		s_mIcons = new map<string, ResourceName>();
		s_mIcons.Set("m151a2_blufor", "{67C1A0F391200001}UI/Textures/Replay/m151a2_blufor.edds");
		s_mIcons.Set("m151a2_opfor", "{67C1A0F391200002}UI/Textures/Replay/m151a2_opfor.edds");
		s_mIcons.Set("m151a2_empty", "{67C1A0F391200003}UI/Textures/Replay/m151a2_empty.edds");
		s_mIcons.Set("m151a2_open_blufor", "{67C1A0F391200004}UI/Textures/Replay/m151a2_open_blufor.edds");
		s_mIcons.Set("m151a2_open_opfor", "{67C1A0F391200005}UI/Textures/Replay/m151a2_open_opfor.edds");
		s_mIcons.Set("m151a2_open_empty", "{67C1A0F391200006}UI/Textures/Replay/m151a2_open_empty.edds");
		s_mIcons.Set("m923a1_blufor", "{67C1A0F391200007}UI/Textures/Replay/m923a1_blufor.edds");
		s_mIcons.Set("m923a1_opfor", "{67C1A0F391200008}UI/Textures/Replay/m923a1_opfor.edds");
		s_mIcons.Set("m923a1_empty", "{67C1A0F391200009}UI/Textures/Replay/m923a1_empty.edds");
		s_mIcons.Set("m998_blufor", "{67C1A0F39120000A}UI/Textures/Replay/m998_blufor.edds");
		s_mIcons.Set("m998_opfor", "{67C1A0F39120000B}UI/Textures/Replay/m998_opfor.edds");
		s_mIcons.Set("m998_empty", "{67C1A0F39120000C}UI/Textures/Replay/m998_empty.edds");
		s_mIcons.Set("m998_open_blufor", "{67C1A0F39120000D}UI/Textures/Replay/m998_open_blufor.edds");
		s_mIcons.Set("m998_open_opfor", "{67C1A0F39120000E}UI/Textures/Replay/m998_open_opfor.edds");
		s_mIcons.Set("m998_open_empty", "{67C1A0F39120000F}UI/Textures/Replay/m998_open_empty.edds");
		s_mIcons.Set("m998_m2hb_blufor", "{67C1A0F391200010}UI/Textures/Replay/m998_m2hb_blufor.edds");
		s_mIcons.Set("m998_m2hb_opfor", "{67C1A0F391200011}UI/Textures/Replay/m998_m2hb_opfor.edds");
		s_mIcons.Set("m998_m2hb_empty", "{67C1A0F391200012}UI/Textures/Replay/m998_m2hb_empty.edds");
		s_mIcons.Set("uaz452_blufor", "{67C1A0F391200013}UI/Textures/Replay/uaz452_blufor.edds");
		s_mIcons.Set("uaz452_opfor", "{67C1A0F391200014}UI/Textures/Replay/uaz452_opfor.edds");
		s_mIcons.Set("uaz452_empty", "{67C1A0F391200015}UI/Textures/Replay/uaz452_empty.edds");
		s_mIcons.Set("uaz469_blufor", "{67C1A0F391200016}UI/Textures/Replay/uaz469_blufor.edds");
		s_mIcons.Set("uaz469_opfor", "{67C1A0F391200017}UI/Textures/Replay/uaz469_opfor.edds");
		s_mIcons.Set("uaz469_empty", "{67C1A0F391200018}UI/Textures/Replay/uaz469_empty.edds");
		s_mIcons.Set("uaz469_open_blufor", "{67C1A0F391200019}UI/Textures/Replay/uaz469_open_blufor.edds");
		s_mIcons.Set("uaz469_open_opfor", "{67C1A0F39120001A}UI/Textures/Replay/uaz469_open_opfor.edds");
		s_mIcons.Set("uaz469_open_empty", "{67C1A0F39120001B}UI/Textures/Replay/uaz469_open_empty.edds");
		s_mIcons.Set("uaz469_pkm_blufor", "{67C1A0F39120001C}UI/Textures/Replay/uaz469_pkm_blufor.edds");
		s_mIcons.Set("uaz469_pkm_opfor", "{67C1A0F39120001D}UI/Textures/Replay/uaz469_pkm_opfor.edds");
		s_mIcons.Set("uaz469_pkm_empty", "{67C1A0F39120001E}UI/Textures/Replay/uaz469_pkm_empty.edds");
		s_mIcons.Set("ural_blufor", "{67C1A0F39120001F}UI/Textures/Replay/ural_blufor.edds");
		s_mIcons.Set("ural_opfor", "{67C1A0F391200020}UI/Textures/Replay/ural_opfor.edds");
		s_mIcons.Set("ural_empty", "{67C1A0F391200021}UI/Textures/Replay/ural_empty.edds");
		s_mIcons.Set("ural_open_blufor", "{67C1A0F391200022}UI/Textures/Replay/ural_open_blufor.edds");
		s_mIcons.Set("ural_open_opfor", "{67C1A0F391200023}UI/Textures/Replay/ural_open_opfor.edds");
		s_mIcons.Set("ural_open_empty", "{67C1A0F391200024}UI/Textures/Replay/ural_open_empty.edds");
		s_mIcons.Set("ural_command_blufor", "{67C1A0F391200025}UI/Textures/Replay/ural_command_blufor.edds");
		s_mIcons.Set("ural_command_opfor", "{67C1A0F391200026}UI/Textures/Replay/ural_command_opfor.edds");
		s_mIcons.Set("ural_command_empty", "{67C1A0F391200027}UI/Textures/Replay/ural_command_empty.edds");
		s_mIcons.Set("btr70_blufor", "{67C1A0F391200028}UI/Textures/Replay/btr70_blufor.edds");
		s_mIcons.Set("btr70_opfor", "{67C1A0F391200029}UI/Textures/Replay/btr70_opfor.edds");
		s_mIcons.Set("btr70_empty", "{67C1A0F39120002A}UI/Textures/Replay/btr70_empty.edds");
		s_mIcons.Set("brdm_blufor", "{67C1A0F39120002B}UI/Textures/Replay/brdm_blufor.edds");
		s_mIcons.Set("brdm_opfor", "{67C1A0F39120002C}UI/Textures/Replay/brdm_opfor.edds");
		s_mIcons.Set("brdm_empty", "{67C1A0F39120002D}UI/Textures/Replay/brdm_empty.edds");
		s_mIcons.Set("lav_blufor", "{67C1A0F39120002E}UI/Textures/Replay/lav_blufor.edds");
		s_mIcons.Set("lav_opfor", "{67C1A0F39120002F}UI/Textures/Replay/lav_opfor.edds");
		s_mIcons.Set("lav_empty", "{67C1A0F391200030}UI/Textures/Replay/lav_empty.edds");
		s_mIcons.Set("s105_blufor", "{67C1A0F391200031}UI/Textures/Replay/s105_blufor.edds");
		s_mIcons.Set("s105_opfor", "{67C1A0F391200032}UI/Textures/Replay/s105_opfor.edds");
		s_mIcons.Set("s105_empty", "{67C1A0F391200033}UI/Textures/Replay/s105_empty.edds");
		s_mIcons.Set("s1203_blufor", "{67C1A0F391200034}UI/Textures/Replay/s1203_blufor.edds");
		s_mIcons.Set("s1203_opfor", "{67C1A0F391200035}UI/Textures/Replay/s1203_opfor.edds");
		s_mIcons.Set("s1203_empty", "{67C1A0F391200036}UI/Textures/Replay/s1203_empty.edds");
		s_mIcons.Set("uh1h_blufor", "{67C1A0F391200037}UI/Textures/Replay/uh1h_blufor.edds");
		s_mIcons.Set("uh1h_opfor", "{67C1A0F391200038}UI/Textures/Replay/uh1h_opfor.edds");
		s_mIcons.Set("uh1h_empty", "{67C1A0F391200039}UI/Textures/Replay/uh1h_empty.edds");
		s_mIcons.Set("man_at_blufor", "{67C1A0F39120003A}UI/Textures/Replay/man_at_blufor.edds");
		s_mIcons.Set("man_at_opfor", "{67C1A0F39120003B}UI/Textures/Replay/man_at_opfor.edds");
		s_mIcons.Set("man_engineer_blufor", "{67C1A0F39120003C}UI/Textures/Replay/man_engineer_blufor.edds");
		s_mIcons.Set("man_engineer_opfor", "{67C1A0F39120003D}UI/Textures/Replay/man_engineer_opfor.edds");
		s_mIcons.Set("man_explosive_blufor", "{67C1A0F39120003E}UI/Textures/Replay/man_explosive_blufor.edds");
		s_mIcons.Set("man_explosive_opfor", "{67C1A0F39120003F}UI/Textures/Replay/man_explosive_opfor.edds");
		s_mIcons.Set("man_medic_blufor", "{67C1A0F391200040}UI/Textures/Replay/man_medic_blufor.edds");
		s_mIcons.Set("man_medic_opfor", "{67C1A0F391200041}UI/Textures/Replay/man_medic_opfor.edds");
		s_mIcons.Set("man_mg_blufor", "{67C1A0F391200042}UI/Textures/Replay/man_mg_blufor.edds");
		s_mIcons.Set("man_mg_opfor", "{67C1A0F391200043}UI/Textures/Replay/man_mg_opfor.edds");
		s_mIcons.Set("man_rifleman_blufor", "{67C1A0F391200044}UI/Textures/Replay/man_rifleman_blufor.edds");
		s_mIcons.Set("man_rifleman_opfor", "{67C1A0F391200045}UI/Textures/Replay/man_rifleman_opfor.edds");
		s_mIcons.Set("man_squadleader_blufor", "{67C1A0F391200046}UI/Textures/Replay/man_squadleader_blufor.edds");
		s_mIcons.Set("man_squadleader_opfor", "{67C1A0F391200047}UI/Textures/Replay/man_squadleader_opfor.edds");
		s_mIcons.Set("man_teamleader_blufor", "{67C1A0F391200048}UI/Textures/Replay/man_teamleader_blufor.edds");
		s_mIcons.Set("man_teamleader_opfor", "{67C1A0F391200049}UI/Textures/Replay/man_teamleader_opfor.edds");
		s_mIcons.Set("man_recon_blufor", "{67C1A0F39120004A}UI/Textures/Replay/man_recon_blufor.edds");
		s_mIcons.Set("man_recon_opfor", "{67C1A0F39120004B}UI/Textures/Replay/man_recon_opfor.edds");
	}
}
