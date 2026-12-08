//! Search field above the item list of an arsenal crate (M6, design: Arsenal whitelist, text search and category
//! bar). Client only. The field is the vanilla search box (WLib_EditBoxSearch.layout with SCR_EditBoxSearchComponent,
//! the one the Game Master content browser uses), added to the crate view's "titleLayout": the empty vertical layout
//! between header and item grid in InventoryContainerGrid.layout and SupplyInventoryContainerGrid.layout, where
//! vanilla only adds and removes its own storage titles (SCR_InventoryStorageBaseUI.c:1349-1393). A high Z order keeps
//! the field below those titles; layouts sort their children by Z order (as SCR_PlayerListMenu.c:214 sorts rows).
//! Typing sets QM_ArsenalFilter's search text; the crate views rebuild once the player pauses (DEBOUNCE_MS), through
//! the inventory menu that listens to GetOnSearch().
//! Below the field sits the category bar: a grid (UniformGridLayout, rows and columns set as
//! SCR_ToolboxMultilineComponent.c:27 does) of vanilla text buttons (WLib_ButtonText.layout, SCR_ButtonTextComponent
//! made toggleable, SCR_ButtonBaseComponent.c:226-247), one per group with items in the open crates. The active group
//! is toggled on; a click selects its group; Ctrl+F / L3 steps through the same groups, so the bar follows.
class QM_ArsenalSearchBar
{
	static const ResourceName LAYOUT = "{67B4F07635959DC7}UI/layouts/WidgetLibrary/EditBox/WLib_EditBoxSearch.layout";
	static const string WIDGET_NAME = "QM_ArsenalSearch";
	static const ResourceName BUTTON_LAYOUT = "{75C912A1C89BE6C2}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonText.layout";
	static const string BAR_NAME = "QM_ArsenalCategories";
	protected static const int Z_ORDER = 1000;
	protected static const int BAR_COLUMNS = 4;
	protected static const float BUTTON_HEIGHT = 30;
	protected static const float BUTTON_PADDING = 2;
	//! Wait this long after the last key before rebuilding: a large crate takes some 60 ms to list
	protected static const int DEBOUNCE_MS = 300;

	protected static ref ScriptInvokerVoid s_OnSearch;
	protected static SCR_EditBoxSearchComponent s_Writing;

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
		ShowBar(titleLayout, show);

		// A view rebuilt after a take shows the text that still filters it
		SCR_EditBoxSearchComponent search = SCR_EditBoxSearchComponent.Cast(field.FindHandler(SCR_EditBoxSearchComponent));
		if (search && !search.IsInWriteMode() && search.GetValue() != QM_ArsenalFilter.GetSearch())
			search.SetValue(QM_ArsenalFilter.GetSearch());
	}

	//------------------------------------------------------------------------------------------------
	//! Builds the category buttons again: which groups have items changes with the crates, the toggle with the group
	protected static void ShowBar(Widget titleLayout, bool show)
	{
		Widget bar = titleLayout.FindAnyWidget(BAR_NAME);
		if (!bar)
		{
			if (!show)
				return;

			bar = GetGame().GetWorkspace().CreateWidget(WidgetType.UniformGridLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, titleLayout);
			if (!bar)
				return;

			bar.SetName(BAR_NAME);
			bar.SetZOrder(Z_ORDER + 1);
		}

		bar.SetVisible(show);
		if (!show)
			return;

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
			if (group != active && !QM_ArsenalFilter.HasAny(group))
				continue;

			Widget button = GetGame().GetWorkspace().CreateWidgets(BUTTON_LAYOUT, bar);
			if (!button)
				continue;

			UniformGridSlot.SetRow(button, index / BAR_COLUMNS);
			UniformGridSlot.SetColumn(button, index % BAR_COLUMNS);
			LayoutSlot.SetPadding(button, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING);
			index++;

			SCR_ButtonTextComponent comp = SCR_ButtonTextComponent.Cast(button.FindHandler(SCR_ButtonTextComponent));
			if (!comp)
				continue;

			comp.SetText(QM_Text.Get("QM_Filter_" + group));
			comp.SetToggleable(true);
			comp.SetToggled(group == active, false, false, true);
			comp.SetData(new QM_ArsenalGroupData(group));
			comp.m_OnClicked.Insert(OnGroupClicked);

			SizeLayoutWidget size = SizeLayoutWidget.Cast(button.GetChildren());
			if (size)
			{
				size.EnableHeightOverride(true);
				size.SetHeightOverride(BUTTON_HEIGHT);
			}
		}

		// Only All: nothing to choose
		bar.SetVisible(index > 1);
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
		GetGame().GetCallqueue().Remove(Fire);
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
