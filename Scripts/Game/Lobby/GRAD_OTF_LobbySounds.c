//------------------------------------------------------------------------------------------------
// LOBBY SOUNDS
//
// The COALITION Lobby plays the sounds of its title card and its end screen at full volume, which is
// far too loud. We play our own copies of them at a quarter of the volume (-12 dB).
// The lobby plays them inside of these methods, so there is no way to call super here.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
modded class COA_PlayerMenuManager
{
	//------------------------------------------------------------------------------------------------
	//! Client: title card at the start of the round
	override void DisplayTitleCard()
	{
		Widget titleCard = GetGame().GetWorkspace().CreateWidgets("{4D2AE199F111C14A}UI/layouts/HUD/Intro/COA_Intro.layout");
		TextWidget.Cast(titleCard.FindAnyWidget("TitleText")).SetText(COA_MissionHelper.SanitizeMissionName(GetGame().GetMissionName()));
		AudioSystem.PlaySound("{67C1A0F391500001}Sounds/OTF_IntroBoom.wav");
		GetGame().GetCallqueue().CallLater(RemoveTitleCardWidget, 4000, false, titleCard);
	}
}

//------------------------------------------------------------------------------------------------
modded class COA_RplBroadcastManager
{
	//------------------------------------------------------------------------------------------------
	//! Client: the round is over, the end screen opens while the sound still plays
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	override void RpcDo_BroadcastOutro(string winningFaction, string resultNote)
	{
		m_sOutroWinningFaction = winningFaction;
		m_sOutroResultNote = resultNote;
		AudioSystem.PlaySound("{67C1A0F391500002}Sounds/OTF_OutroCrescendo.wav");
		GetGame().GetCallqueue().CallLater(OpenOutro, 2831, false);
	}
}
