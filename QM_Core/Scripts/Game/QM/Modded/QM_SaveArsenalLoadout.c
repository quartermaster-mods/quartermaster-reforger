//! The vanilla "Save loadout" crate action (design: Arsenal whitelist, vanilla save and load). A saved arsenal loadout
//! is only used from the deploy menu (SCR_PlayerArsenalLoadout), and QM hides and refuses vanilla loadouts while the
//! faction has QM roles (QM_LoadoutManager.QM_FilterForFaction, CanAssignLoadout_S). Saving would do nothing then,
//! so the action is hidden; the locker takes its place. Factions without QM roles keep the vanilla behaviour.
modded class SCR_SaveArsenalLoadout
{
	//------------------------------------------------------------------------------------------------
	//! SCR_SaveArsenalLoadoutAction.c:16; the role slot table replicates, so the owner can decide
	override protected bool CanBeShownScript(IEntity user)
	{
		if (!super.CanBeShownScript(user))
			return false;

		return !QM_FactionHasRoles(user);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_SaveArsenalLoadoutAction.c:205; the same on the server, in case a client shows the action anyway
	override protected void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (QM_FactionHasRoles(pUserEntity))
			return;

		super.PerformAction(pOwnerEntity, pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	protected bool QM_FactionHasRoles(IEntity user)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		return loadoutManager && loadoutManager.QM_HasRolesForFaction(QM_RuleEngine.FactionOf(user));
	}
}
