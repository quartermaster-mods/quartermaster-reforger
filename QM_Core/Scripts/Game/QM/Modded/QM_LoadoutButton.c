//! Deploy menu icons of QM role slots (design: Roles, spawn and restart). Vanilla reads the icon from the
//! loadout's spawn prefab (SCR_LoadoutRequestUIComponent.c:956 and 733); a QM slot spawns the faction's player
//! character but shows the icon of the role's catalog character.
modded class SCR_LoadoutButton
{
	//------------------------------------------------------------------------------------------------
	override SCR_EditableEntityUIInfo GetUIInfo()
	{
		SCR_EditableEntityUIInfo info = QM_RoleSlotLoadout.QM_GetIconInfo(m_Loadout);
		if (info)
			return info;

		return super.GetUIInfo();
	}
}

modded class SCR_LoadoutRequestUIComponent
{
	//------------------------------------------------------------------------------------------------
	override SCR_EditableEntityUIInfo GetUIInfo(SCR_BasePlayerLoadout loadout)
	{
		SCR_EditableEntityUIInfo info = QM_RoleSlotLoadout.QM_GetIconInfo(loadout);
		if (info)
			return info;

		return super.GetUIInfo(loadout);
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla leaves this empty (SCR_LoadoutRequestUIComponent.c:218), so the list never follows other players'
	//! choices. With role limits a role can fill up or free up while the menu is open: rebuild the list once.
	override protected void OnLoadoutsChanged(SCR_BasePlayerLoadout loadout, int newCount)
	{
		super.OnLoadoutsChanged(loadout, newCount);

		if (!m_LoadoutManager || !m_LoadoutManager.QM_IsLimitActive() || !QM_RoleSlotLoadout.Cast(loadout))
			return;

		GetGame().GetCallqueue().Remove(QM_RefreshRoles);
		GetGame().GetCallqueue().CallLater(QM_RefreshRoles, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_RefreshRoles()
	{
		if (m_PlyFactionAffilComp && m_LoadoutSelector)
			ShowAvailableLoadouts(m_PlyFactionAffilComp.GetAffiliatedFaction());
	}
}
