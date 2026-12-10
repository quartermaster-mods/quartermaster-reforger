//! deploy.roleOnMap (design: Role on the map): the first deploy menu (faction, group, role) shows no role list once
//! the server has preselected a role (QM_RoleService.GiveFirstFreeRole_S), so the player picks the role only on the
//! map, next to the spawn point. Its Continue then works with the preselected role (SCR_RoleSelectionMenu.c:303-315).
//! Without a preselected role (none free) the list shows as in vanilla.
modded class SCR_RoleSelectionMenu
{
	//------------------------------------------------------------------------------------------------
	protected bool QM_HideRoleList()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		return loadoutManager && loadoutManager.QM_IsRoleOnMap() && m_PlyLoadoutComp && m_PlyLoadoutComp.GetLoadout();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla shows the role list on the right once the player is in a group (SCR_RoleSelectionMenu.c:265-279)
	override protected void ShowLoadoutList()
	{
		if (QM_HideRoleList())
		{
			ShowGroupPlayerList();
			return;
		}

		super.ShowLoadoutList();
	}

	//------------------------------------------------------------------------------------------------
	//! The preselected role arrives as a loadout response (SCR_RoleSelectionMenu.c:432-443): Continue turns on,
	//! and the list that may have shown meanwhile goes away
	override protected void OnPlayerLoadoutResponse(SCR_PlayerLoadoutComponent component, int loadoutIndex, bool response)
	{
		super.OnPlayerLoadoutResponse(component, loadoutIndex, response);
		if (QM_HideRoleList())
			ShowGroupPlayerList();
	}
}
