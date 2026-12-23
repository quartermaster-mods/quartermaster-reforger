//! Search field above the item list of an arsenal crate (M6, design: Arsenal whitelist, text search and category
//! bar). Client only. The field is the vanilla search box (WLib_EditBoxSearch.layout with SCR_EditBoxSearchComponent,
//! the one the Game Master content browser uses), added to the crate view's "titleLayout": the empty vertical layout
//! between header and item grid in InventoryContainerGrid.layout and SupplyInventoryContainerGrid.layout, where
//! vanilla only adds and removes its own storage titles (SCR_InventoryStorageBaseUI.c:1349-1393). A high Z order keeps
//! the field below those titles; layouts sort their children by Z order (as SCR_PlayerListMenu.c:214 sorts rows).
//! Typing sets QM_ArsenalFilter's search text; the crate views rebuild once the player pauses (DEBOUNCE_MS), through
//! the inventory menu that listens to GetOnSearch().
//! Left of the crate view stands the category bar: a column of vanilla text buttons (WLib_ButtonText.layout,
//! SCR_ButtonTextComponent made toggleable, SCR_ButtonBaseComponent.c:226-247), one per group with items in the open
//! crates, with their number. The view clips what lies outside it (tested 9 December 2026), so the column hangs in the inventory menu's
//! root and is placed by the view's screen position, as SCR_WidgetHighlightUIComponent.c:64-67 places a highlight.
//! One column per menu, next to the arsenal view shown last. The active group
//! is toggled on; a click selects its group; Ctrl+F / L3 steps through the same groups, so the bar follows.
class QM_ArsenalSearchBar
{
	static const ResourceName LAYOUT = "{67B4F07635959DC7}UI/layouts/WidgetLibrary/EditBox/WLib_EditBoxSearch.layout";
	static const string WIDGET_NAME = "QM_ArsenalSearch";
	static const ResourceName BUTTON_LAYOUT = "{75C912A1C89BE6C2}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonText.layout";
	static const string BAR_NAME = "QM_ArsenalCategories";
	protected static const int Z_ORDER = 1000;
	//! Gap to the crate view, and the top offset: below the view's header (62 + 4 in InventoryContainerGrid.layout)
	protected static const float BAR_GAP = 8;
	protected static const float BAR_TOP = 66;
	protected static const float BUTTON_HEIGHT = 32;
	protected static const float BUTTON_PADDING = 2;
	protected static const float TEXT_PADDING = 10;
	//! Wait this long after the last key before rebuilding: a large crate takes some 60 ms to list
	protected static const int DEBOUNCE_MS = 300;

	protected static ref ScriptInvokerVoid s_OnSearch;
	protected static SCR_EditBoxSearchComponent s_Writing;
	//! The arsenal view the column stands next to; cleared when the inventory closes (Reset)
	protected static Widget s_wView;
	//! Place: frames tried, frames the view kept its position, and the position seen last
	protected static const int PLACE_FRAMES = 60;
	protected static const int STABLE_FRAMES = 3;
	protected static int s_iPlaceFrames;
	protected static int s_iStableFrames;
	//! Set to -1 when a placement starts (no static initializer, CLAUDE.md rule 3)
	protected static float s_fPlacedX;
	protected static float s_fPlacedY;

	//------------------------------------------------------------------------------------------------
	//! The inventory menu rebuilds the crate views on this
	static ScriptInvokerVoid GetOnSearch()
	{
		if (!s_OnSearch)
			s_OnSearch = new ScriptInvokerVoid();

		return s_OnSearch;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the field in a crate view (creates it once), or hides it while the view shows another storage
	static void Show(Widget viewRoot, bool show)
	{
		if (!viewRoot)
			return;

		// Views without the vanilla grid layout (inventory mods with their own view) get nothing
		Widget titleLayout = viewRoot.FindAnyWidget("titleLayout");
		if (!titleLayout)
			return;

		Widget field = titleLayout.FindAnyWidget(WIDGET_NAME);
		if (!field)
		{
			if (!show)
				return;

			field = GetGame().GetWorkspace().CreateWidgets(LAYOUT, titleLayout);
			if (!field)
				return;

			field.SetName(WIDGET_NAME);
			field.SetZOrder(Z_ORDER);
			SCR_EditBoxSearchComponent search = SCR_EditBoxSearchComponent.Cast(field.FindHandler(SCR_EditBoxSearchComponent));
			if (search)
			{
				search.SetMessage(QM_Text.Get("QM_Arsenal_Search"));
				search.m_OnChanged.Insert(OnChanged);
				search.m_OnConfirm.Insert(OnConfirm);
				search.m_OnWriteModeEnter.Insert(OnWriteModeEnter);
				search.m_OnWriteModeLeave.Insert(OnWriteModeLeave);
			}
		}

		field.SetVisible(show);
		ShowBar(viewRoot, show);

		// A view rebuilt after a take shows the text that still filters it
		SCR_EditBoxSearchComponent search = SCR_EditBoxSearchComponent.Cast(field.FindHandler(SCR_EditBoxSearchComponent));
		if (search && !search.IsInWriteMode() && search.GetValue() != QM_ArsenalFilter.GetSearch())
			search.SetValue(QM_ArsenalFilter.GetSearch());
	}

	//------------------------------------------------------------------------------------------------
	//! Builds the category buttons again: which groups have items changes with the crates, the toggle with the group
	protected static void ShowBar(Widget viewRoot, bool show)
	{
		if (!show)
		{
			// Another storage in the view the column belongs to, or that view is gone (an opened crate was closed,
			// SCR_InventoryMenuUI.c:1677-1684 rebuilds the vicinity panel then): hide it until an arsenal view shows
			if (viewRoot == s_wView || !s_wView || !s_wView.GetParent())
			{
				Widget old = FindBar(viewRoot);
				if (old)
					old.SetVisible(false);
			}

			return;
		}

		s_wView = viewRoot;
		Widget size = FindBar(viewRoot);
		Widget bar;
		if (size)
			bar = size.GetChildren();

		if (!bar)
		{
			Widget menuRoot = MenuRootOf(viewRoot);
			if (!FrameWidget.Cast(menuRoot))
				return;

			// SizeLayout (fixed width) holding a VerticalLayout, both by type as SCR_TabViewComponent.c:266 and
			// SCR_HUDGroupUIComponent.c:127 create them
			WorkspaceWidget workspace = GetGame().GetWorkspace();
			size = workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, menuRoot);
			if (!size)
				return;

			size.SetName(BAR_NAME);
			// As wide as the longest name in the game language; the position is its right edge (alignment 1, 0),
			// so the width needs no measuring (size to content and alignment as SCR_MapUIElementContainer.c:312-313)
			FrameSlot.SetSizeToContent(size, true);
			FrameSlot.SetAlignment(size, 1, 0);
			bar = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, size);
			if (!bar)
				return;
		}

		Widget child = bar.GetChildren();
		while (child)
		{
			Widget next = child.GetSibling();
			child.RemoveFromHierarchy();
			child = next;
		}

		array<string> groups = {};
		QM_ArsenalFilter.GetGroups(groups);
		string active = QM_ArsenalFilter.GetGroup();
		int index;
		foreach (string group : groups)
		{
			int count = QM_ArsenalFilter.Count(group);
			if (group != active && group != QM_ArsenalFilter.ALL && count == 0)
				continue;

			Widget button = GetGame().GetWorkspace().CreateWidgets(BUTTON_LAYOUT, bar);
			if (!button)
				continue;

			LayoutSlot.SetPadding(button, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING);
			// Every button as wide as the widest (SCR_ToolboxComponent.c:52 stretches its buttons the same way)
			LayoutSlot.SetHorizontalAlign(button, LayoutHorizontalAlign.Stretch);
			index++;

			SCR_ButtonTextComponent comp = SCR_ButtonTextComponent.Cast(button.FindHandler(SCR_ButtonTextComponent));
			if (!comp)
				continue;

			comp.SetText(QM_Text.Get("QM_Filter_" + group) + " [" + count.ToString() + "]");
			comp.SetToggleable(true);
			comp.SetToggled(group == active, false, false, true);
			comp.SetData(new QM_ArsenalGroupData(group));
			comp.m_OnClicked.Insert(OnGroupClicked);

			// Some room left and right of the name ("Text" in WLib_ButtonText.layout)
			Widget text = button.FindAnyWidget("Text");
			if (text)
				AlignableSlot.SetPadding(text, TEXT_PADDING, 0, TEXT_PADDING, 0);

			SizeLayoutWidget buttonSize = SizeLayoutWidget.Cast(button.GetChildren());
			if (buttonSize)
			{
				buttonSize.EnableHeightOverride(true);
				buttonSize.SetHeightOverride(BUTTON_HEIGHT);
			}
		}

		// Only All: nothing to choose
		size.SetVisible(index > 1);
		// The view gets its screen position in a later layout pass: a crate opened as a separate storage is a new
		// widget, and the vicinity panel above it is rebuilt right after (SCR_InventoryMenuUI.c:1647-1663)
		s_iPlaceFrames = 0;
		s_iStableFrames = 0;
		s_fPlacedX = -1;
		s_fPlacedY = -1;
		GetGame().GetCallqueue().Remove(Place);
		GetGame().GetCallqueue().CallLater(Place, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Left of the view, at the height of its search field. Placed again every frame until the view has a size and
	//! kept its position for STABLE_FRAMES frames (at most PLACE_FRAMES): a view without a layout pass yet reports
	//! position 0, 0, which put the column off screen.
	protected static void Place()
	{
		if (!s_wView)
			return;

		Widget size = FindBar(s_wView);
		if (!size)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		float x, y, w, h;
		s_wView.GetScreenPos(x, y);
		s_wView.GetScreenSize(w, h);
		if (w > 0 && x == s_fPlacedX && y == s_fPlacedY)
			s_iStableFrames++;
		else
			s_iStableFrames = 0;

		s_fPlacedX = x;
		s_fPlacedY = y;
		FrameSlot.SetPos(size, workspace.DPIUnscale(x) - BAR_GAP, workspace.DPIUnscale(y) + BAR_TOP);

		s_iPlaceFrames++;
		if (s_iStableFrames < STABLE_FRAMES && s_iPlaceFrames < PLACE_FRAMES)
			GetGame().GetCallqueue().CallLater(Place, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static Widget FindBar(Widget viewRoot)
	{
		Widget menuRoot = MenuRootOf(viewRoot);
		if (!menuRoot)
			return null;

		return menuRoot.FindAnyWidget(BAR_NAME);
	}

	//------------------------------------------------------------------------------------------------
	//! The topmost widget above the view below the workspace: the inventory menu's root frame. The workspace is a
	//! parent too (client log 20 December 2026: the walk ended at 'Game workspace', so no column was built).
	protected static Widget MenuRootOf(Widget w)
	{
		while (w && w.GetParent() && !WorkspaceWidget.Cast(w.GetParent()))
		{
			w = w.GetParent();
		}

		return w;
	}

	//------------------------------------------------------------------------------------------------
	//! A category button: select its group (the base class has toggled it already, the rebuild sets every toggle)
	protected static void OnGroupClicked(SCR_ButtonBaseComponent comp)
	{
		QM_ArsenalGroupData data = QM_ArsenalGroupData.Cast(comp.GetData());
		if (!data)
			return;

		QM_ArsenalFilter.Select(data.m_sGroup);
		// The rebuild removes this button, so not inside its own click event
		GetGame().GetCallqueue().Remove(Fire);
		GetGame().GetCallqueue().CallLater(Fire, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Is the player typing into a search field? Inventory keys (F equips) must not act then
	static bool IsWriting()
	{
		return s_Writing && s_Writing.IsInWriteMode();
	}

	//------------------------------------------------------------------------------------------------
	//! Ends typing: while an edit box is in write mode, vanilla locks the other widgets
	//! (SCR_EditBoxComponent.c:458), so the next click would only end it. Focus cleared as SCR_ChatPanel.c:240 does.
	static void StopWriting()
	{
		if (!IsWriting())
			return;

		s_Writing = null;
		GetGame().GetWorkspace().SetFocusedWidget(null);
	}

	//------------------------------------------------------------------------------------------------
	//! The inventory closed: forget the field and any pending rebuild
	static void Reset()
	{
		s_Writing = null;
		s_wView = null;
		GetGame().GetCallqueue().Remove(Fire);
		GetGame().GetCallqueue().Remove(Place);
		GetGame().GetCallqueue().Remove(StopWriting);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ChangeableComponentBase.m_OnChanged (SCR_EditBoxComponent.c:228 invokes it with the component and the text)
	protected static void OnChanged(SCR_EditBoxComponent comp, string text)
	{
		if (!QM_ArsenalFilter.SetSearch(text))
			return;

		GetGame().GetCallqueue().Remove(Fire);
		GetGame().GetCallqueue().CallLater(Fire, DEBOUNCE_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_EditBoxComponent.m_OnConfirm (:318): Enter ends typing and rebuilds now, so the next click takes an item
	protected static void OnConfirm(SCR_EditBoxComponent comp, string text)
	{
		QM_ArsenalFilter.SetSearch(text);
		// Not inside the edit box's own event: clearing the focus there invokes its handler again
		// ("ScriptInvoker: Recursive call of Invoke", SCR_EventHandlerComponent.c:51)
		GetGame().GetCallqueue().CallLater(StopWriting, 0, false);
		GetGame().GetCallqueue().Remove(Fire);
		Fire();
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnWriteModeEnter()
	{
		// The invoker passes no component; the field that has the focus is the one being written
		s_Writing = null;
		Widget focused = GetGame().GetWorkspace().GetFocusedWidget();
		while (focused && !s_Writing)
		{
			s_Writing = SCR_EditBoxSearchComponent.Cast(focused.FindHandler(SCR_EditBoxSearchComponent));
			focused = focused.GetParent();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnWriteModeLeave(string text)
	{
		s_Writing = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Fire()
	{
		if (s_OnSearch)
			s_OnSearch.Invoke();
	}
}

//! The group a category button selects
class QM_ArsenalGroupData : Managed
{
	string m_sGroup;

	//------------------------------------------------------------------------------------------------
	void QM_ArsenalGroupData(string group)
	{
		m_sGroup = group;
	}
}
