//! QM CMA Compat: Congos Mission Architect's role kits and QM roles, the admin decides who is in charge (sources.roles).
//! - "qm" (default): QM roles in the deploy menu; CMA's kits stay hidden for factions with QM roles.
//! - "cma": this provider, which offers no QM roles. Every faction then shows its own loadouts and CMA's role kits,
//!   the vanilla "Save loadout" (with CMA's "/ role kit") comes back, and QM's arsenal rules apply without a role
//!   profile, the same path as roles.enabled false (QM_RoleService.PublishRoles).
//! CMA is never referenced by class: without it, "cma" simply means no QM roles.

//------------------------------------------------------------------------------------------------
class QM_CMARoleProvider : QM_RoleProvider
{
	static const string ID = "cma";

	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "Congos Mission Architect role kits (no QM roles)";
	}

	//------------------------------------------------------------------------------------------------
	//! No QM roles: CMA's kits and the factions' own loadouts take the deploy menu
	override void GetRoles(notnull array<ref QM_Role> outRoles)
	{
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_BaseGameMode
{
	//------------------------------------------------------------------------------------------------
	//! Before super: the role table is built at game start and reads the provider in charge
	protected override void OnGameStart()
	{
		QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_ROLES, QM_CMARoleProvider.ID, new QM_CMARoleProvider());
		super.OnGameStart();
	}
}
