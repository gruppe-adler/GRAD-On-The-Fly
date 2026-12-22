//------------------------------------------------------------------------------------------------
//! Shared helpers for faction, slot and phase questions. The COALITION Lobby uses the faction keys
//! BLUFOR/OPFOR, vanilla content uses US/USSR, RHS uses RHS_USAF/RHS_AFRF; everything in this mod works with the "side" returned here.
class GRAD_OTF_Utils
{
	static const string SIDE_BLUFOR = "BLUFOR";
	static const string SIDE_OPFOR = "OPFOR";
	static const string SIDE_NONE = "";

	//------------------------------------------------------------------------------------------------
	//! \return SIDE_BLUFOR, SIDE_OPFOR or SIDE_NONE
	static string FactionKeyToSide(string factionKey)
	{
		if (factionKey == "BLUFOR" || factionKey == "US" || factionKey == "RHS_USAF")
			return SIDE_BLUFOR;

		if (factionKey == "OPFOR" || factionKey == "USSR" || factionKey == "RHS_AFRF")
			return SIDE_OPFOR;

		return SIDE_NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Side of the lobby slot of a player. Stays valid when the player is dead and spectating.
	static string GetPlayerSide(int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (slottingManager)
		{
			COA_SlotData slotData = slottingManager.GetPlayerSlotData(playerId);
			if (slotData)
				return FactionKeyToSide(slotData.GetSlotFactionKey());
		}

		// without a slot (e.g. testing without the lobby)
		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		if (!faction)
			return SIDE_NONE;

		return FactionKeyToSide(faction.GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	//! The commander of a side is whoever sits in its company commander slot
	static bool IsCommander(int playerId)
	{
		COA_SlottingManager slottingManager = COA_SlottingManager.GetInstance();
		if (!slottingManager)
			return false;

		COA_SlotData slotData = slottingManager.GetPlayerSlotData(playerId);
		if (!slotData)
			return false;

		return slotData.GetSlotRole() == COA_EGearRole.COMPANY_COMMANDER;
	}

	//------------------------------------------------------------------------------------------------
	static SCR_PlayerController GetPlayerController(int playerId)
	{
		return SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
	}

	//------------------------------------------------------------------------------------------------
	//! \return the living character of a player, null when dead, spectating or not spawned
	static SCR_ChimeraCharacter GetLivingCharacter(int playerId)
	{
		PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!controller)
			return null;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(controller.GetControlledEntity());

		// somebody who is remote controlling or using the game master camera still owns their character
		if (!character)
			character = SCR_ChimeraCharacter.Cast(SCR_PossessingManagerComponent.GetPlayerMainEntity(playerId));

		if (!character || COA_EntityHelper.IsSpectator(character))
			return null;

		CharacterControllerComponent characterController = character.GetCharacterController();
		if (!characterController || characterController.IsDead())
			return null;

		return character;
	}

	//------------------------------------------------------------------------------------------------
	//! Current phase, GAMEMASTER when there is no manager in the world
	static EOnTheFlyPhase GetPhase()
	{
		GRAD_OnTheFlyManager manager = GRAD_OnTheFlyManager.GetInstance();
		if (!manager)
			return EOnTheFlyPhase.GAMEMASTER;

		return manager.GetOnTheFlyPhase();
	}

	//------------------------------------------------------------------------------------------------
	//! Whether less than the given time has passed in the GAME phase. Always true before the GAME phase.
	static bool IsWithinGameTime(int seconds)
	{
		GRAD_OnTheFlyManager manager = GRAD_OnTheFlyManager.GetInstance();
		if (!manager)
			return false;

		if (manager.GetOnTheFlyPhase() < EOnTheFlyPhase.GAME)
			return true;

		return manager.GetPhaseElapsedSeconds() <= seconds;
	}
}
