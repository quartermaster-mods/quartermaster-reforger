//! Page buttons for the role list of the first deploy menu (role selection). The list shows 6 roles per page
//! (LoadoutSelector.layout:252) and pages with MenuTabLeft/MenuTabRight, Q/E or LB/RB (:254-255), but
//! SCR_LoadoutGallery turns these listeners off when it is created (SCR_LoadoutGallery.c:23) and only the map deploy
//! menu turns them on again (SCR_RespawnMenuWidgetComponent.c:130 and 140). Vanilla rarely has more than 6 roles;
//! with QM it is common, so roles from the seventh on could not be picked in the first menu.
//! QM adds two buttons to the menu's footer, made like SCR_DynamicFooterComponent.CreateButtonAtPosition does
//! (SCR_DynamicFooterComponent.c:149-190). An input button shows the key of the current device and listens to its
//! action itself (SCR_InputButtonComponent.c:317, 593-611), but only while it is visible, its menu has focus and no
//! dialog is on top (:726-743). So the buttons are shown only while the role list is showing and has more than one
//! page, and the gallery's own listeners stay off: one press, one page. The map menu is left as it is: there LB/RB
//! also change the spawn point (chimeraInputCommon.conf:3697-3727) and vanilla pages only while the list has focus.
modded class SCR_LoadoutGallery
{
	//------------------------------------------------------------------------------------------------
	bool QM_HasMorePages()
	{
		return m_iCountShownItems > 0 && m_aWidgets.Count() > m_iCountShownItems;
	}

	//------------------------------------------------------------------------------------------------
	bool QM_IsShown()
	{
		return m_wRoot && m_wRoot.IsVisibleInHierarchy();
	}
}

modded class SCR_LoadoutRequestUIComponent
{
	//------------------------------------------------------------------------------------------------
	SCR_LoadoutGallery QM_GetSelector()
	{
		return m_LoadoutSelector;
	}
}

modded class SCR_RoleSelectionMenu
{
	//! The footer button of the role selection menu (RoleSelectionMenu.layout:611)
	protected static const ResourceName QM_PAGE_BUTTON_LAYOUT = "{08CF3B69CB1ACBC4}UI/layouts/WidgetLibrary/Buttons/WLib_NavigationButton.layout";

	protected SCR_InputButtonComponent m_QM_PrevPageButton;
	protected SCR_InputButtonComponent m_QM_NextPageButton;
	protected bool m_bQM_PageButtonsShown;

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		Widget footer = GetRootWidget().FindAnyWidget("Navigation");
		if (!footer)
			return;

		m_QM_PrevPageButton = QM_CreatePageButton(footer, "QM_PrevPage", "#QM_Deploy_PrevPage", "MenuTabLeft");
		m_QM_NextPageButton = QM_CreatePageButton(footer, "QM_NextPage", "#QM_Deploy_NextPage", "MenuTabRight");
		if (m_QM_PrevPageButton)
			m_QM_PrevPageButton.m_OnActivated.Insert(QM_OnPrevPage);
		if (m_QM_NextPageButton)
			m_QM_NextPageButton.m_OnActivated.Insert(QM_OnNextPage);

		// Order: the vanilla buttons, then the page buttons, then "Continue" (CloseButton, aligned right)
		Widget close = footer.FindAnyWidget("CloseButton");
		array<ref Widget> children = {};
		SCR_WidgetHelper.GetAllChildren(footer, children);
		int order;
		foreach (Widget child : children)
		{
			if (child == close)
				continue;

			child.SetZOrder(order);
			order++;
		}

		if (!close)
			return;

		close.SetZOrder(order);

		// Right next to "Continue": vanilla lets CloseButton fill the free space and aligns it right
		// (RoleSelectionMenu.layout:675-678). The first page button takes over that space instead, so both page
		// buttons sit right before "Continue". Auto is the size mode the layouts write as "SizeMode Auto".
		if (m_QM_PrevPageButton)
		{
			Widget prev = m_QM_PrevPageButton.GetRootWidget();
			LayoutSlot.SetSizeMode(prev, LayoutSizeMode.Fill);
			LayoutSlot.SetHorizontalAlign(prev, LayoutHorizontalAlign.Right);
			LayoutSlot.SetSizeMode(close, LayoutSizeMode.Auto);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		if (!m_QM_PrevPageButton || !m_QM_NextPageButton)
			return;

		SCR_LoadoutGallery selector = QM_GetRoleSelector();
		bool show = selector && selector.QM_IsShown() && selector.QM_HasMorePages();
		if (show == m_bQM_PageButtonsShown)
			return;

		m_bQM_PageButtonsShown = show;
		m_QM_PrevPageButton.SetVisible(show, false);
		m_QM_NextPageButton.SetVisible(show, false);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_InputButtonComponent QM_CreatePageButton(notnull Widget footer, string name, string label, string action)
	{
		Widget w = GetGame().GetWorkspace().CreateWidgets(QM_PAGE_BUTTON_LAYOUT, footer);
		if (!w)
			return null;

		SCR_InputButtonComponent button = SCR_InputButtonComponent.FindComponent(w);
		if (!button)
		{
			w.RemoveFromHierarchy();
			return null;
		}

		w.SetName(name);
		AlignableSlot.SetPadding(w, 0, 0, 20, 0);
		button.SetVisible(false, false);
		button.SetLabel(label);
		button.SetAction(action);
		return button;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_LoadoutGallery QM_GetRoleSelector()
	{
		if (!m_LoadoutRequestUIHandler)
			return null;

		return m_LoadoutRequestUIHandler.QM_GetSelector();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnPrevPage()
	{
		SCR_LoadoutGallery selector = QM_GetRoleSelector();
		if (selector)
			selector.OnCustomLeft();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnNextPage()
	{
		SCR_LoadoutGallery selector = QM_GetRoleSelector();
		if (selector)
			selector.OnCustomRight();
	}
}
