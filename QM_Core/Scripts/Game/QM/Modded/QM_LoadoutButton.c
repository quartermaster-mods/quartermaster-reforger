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
}
