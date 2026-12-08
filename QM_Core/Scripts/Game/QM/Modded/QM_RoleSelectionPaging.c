//! Page switching in the role list of the first deploy menu (role selection). The list shows 6 roles per page and
//! pages with MenuTabLeft/MenuTabRight, Q/E or LB/RB (LoadoutSelector.layout:252-255), but SCR_LoadoutGallery turns
//! these listeners off when it is created (SCR_LoadoutGallery.c:23) and only the map deploy menu turns them on again
//! (SCR_RespawnMenuWidgetComponent.c:130 and 140). Vanilla rarely has more than 6 roles; with QM it is common, so
//! roles from the seventh on could not be picked in the first menu. The role selection layout does not use these
//! actions otherwise (RoleSelectionMenu.layout:621-682), and the gallery ignores them while the role list is hidden
//! (SCR_GalleryComponent.c:258 and 273).
modded class SCR_LoadoutRequestUIComponent
{
	//------------------------------------------------------------------------------------------------
	//! Turn the role list's page switching on or off (SCR_LoadoutGallery.c:62, safe to call twice).
	void QM_EnableSelectorPaging(bool enable)
	{
		if (m_LoadoutSelector)
			m_LoadoutSelector.EnablePagingInputListeners(enable);
	}
}

modded class SCR_RoleSelectionMenu
{
	//------------------------------------------------------------------------------------------------
	//! On while the menu has focus, off while a dialog (pause, group menu, chat) is on top of it.
	override void OnMenuFocusGained()
	{
		super.OnMenuFocusGained();
		QM_SetRolePaging(true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuFocusLost()
	{
		QM_SetRolePaging(false);
		super.OnMenuFocusLost();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		QM_SetRolePaging(false);
		super.OnMenuClose();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_SetRolePaging(bool enable)
	{
		if (m_LoadoutRequestUIHandler)
			m_LoadoutRequestUIHandler.QM_EnableSelectorPaging(enable);
	}
}
