//! Role icon in the player list (design: Role icon in the player list). Vanilla sets the icon of a row from the
//! character prefab of the player's loadout (SCR_PlayerListMenu.CreateEntry, the m_wLoadoutIcon block); every QM
//! role slot spawns the faction's player character, so all QM roles would show the same icon. QM sets the icon of
//! the role instead, the same one the deploy menu shows (QM_RoleSlotLoadout.QM_GetIconInfo).
//! Visibility follows vanilla with ui.playerListRoles "faction": the own faction, the Game Master sees all;
//! "all" shows every player's role icon (coop and PvE); "off" leaves the vanilla icon.
modded class SCR_PlayerListMenu
{
	//------------------------------------------------------------------------------------------------
	override void CreateEntry(int id, SCR_PlayerDelegateEditorComponent editorDelegateManager)
	{
		super.CreateEntry(id, editorDelegateManager);
		QM_SetRoleIcon(id);
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_SetRoleIcon(int playerId)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return;

		int mode = loadoutManager.QM_GetPlayerListRoles();
		if (mode == SCR_LoadoutManager.QM_PLAYER_LIST_OFF)
			return;

		SCR_PlayerListEntry entry;
		foreach (SCR_PlayerListEntry candidate : m_aEntries)
		{
			if (candidate && candidate.m_iID == playerId)
			{
				entry = candidate;
				break;
			}
		}

		if (!entry || !entry.m_wLoadoutIcon)
			return;

		SCR_EditableEntityUIInfo info = QM_RoleSlotLoadout.QM_GetIconInfo(loadoutManager.GetPlayerLoadout(playerId));
		if (!info)
			return;

		// "faction": vanilla already hid the icon of other factions' players (not for the Game Master)
		if (mode == SCR_LoadoutManager.QM_PLAYER_LIST_ALL)
			entry.m_wLoadoutIcon.SetVisible(true);

		if (entry.m_wLoadoutIcon.IsVisible())
			info.SetIconTo(entry.m_wLoadoutIcon);
	}
}
