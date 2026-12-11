//! Uniform override for spawns without a QM role (QM_Camo). A modded config class keeps the vanilla attribute
//! (SCR_PlayerFactionLoadout.c:1), else the last compiled modded class decides it.
[BaseContainerProps(configRoot: true), BaseContainerCustomTitleField("m_sLoadoutName")]
modded class SCR_FactionPlayerLoadout
{
	//------------------------------------------------------------------------------------------------
	//! The scenario's soldier (SCR_PlayerLoadout.c:14-17), as the matching soldier of the faction's chosen set when
	//! camo.override is on. QM role slots map their soldier in QM_RoleService.PublishRoles; saved arsenal loadouts
	//! stay as saved.
	override ResourceName GetLoadoutResource()
	{
		ResourceName prefab = super.GetLoadoutResource();
		if (QM_RoleSlotLoadout.Cast(this) || SCR_PlayerArsenalLoadout.Cast(this))
			return prefab;

		return QM_Camo.Map(m_sAffiliatedFaction, prefab);
	}
}
