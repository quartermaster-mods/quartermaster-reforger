//! Locker menu (M6, design: Loadout locker, optional menu; config locker.menu). Left the loadouts the server offers
//! the player at this locker, right the item list of the selected one, grouped like the arsenal category filter,
//! with its cost. Built on the vanilla configurable dialog (SCR_ConfigurableDialogUI.c): its base layout
//! ConfigurableDialog.layout, opened through the vanilla ConfigurableDialog menu, so QM needs no menu config and no
//! layout of its own. The preset is made in script; CreateByPreset (:148) adds this object as the dialog handler.
//! Controller: up and down select (the preview follows the focus), A takes, B closes. Mouse: click selects.
class QM_LockerDialog : SCR_ConfigurableDialogUi
{
	//! The server refuses a take from further away (QM_LockerService.TakeFromMenu); the menu closes there as well
	static const float REACH_M = 5;

	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName TEXT_LAYOUT = "{3FF33FC224E0C76C}UI/layouts/WidgetLibrary/RichTextWidgets/RichText_BodySmall.layout";

	protected static const float WIDTH = 960;
	protected static const float LIST_WIDTH = 340;
	protected static const float HEIGHT = 520;
	protected static const float COLUMN_GAP = 24;
	protected static const float BUTTON_HEIGHT = 36;
	protected static const float BUTTON_PADDING = 2;
	protected static const float TEXT_PADDING = 10;
	protected static const float GROUP_GAP = 10;
	//! Prefix of a group name in the lines of ShowLines
	protected static const string HEADING = "#QM#";

	protected static QM_LockerDialog s_Current;

	protected IEntity m_Locker;
	protected int m_iSelected = -1;
	protected int m_iShownCooldown = -1;
	protected ref array<Widget> m_aButtons = {};
	//! slot -> answer of the server, kept while the menu is open
	protected ref map<int, ref QM_LockerPreview> m_mPreviews = new map<int, ref QM_LockerPreview>();
	protected Widget m_wItems;

	//------------------------------------------------------------------------------------------------
	//! Opens the menu for this locker (client, from QM_LockerMenuAction)
	static void Open(IEntity locker)
	{
		if (s_Current || !locker)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_Locker";
		preset.m_sTitle = QM_Text.Get("QM_Locker_Name");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(NewButton(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(NewButton(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_LockerDialog dialog = new QM_LockerDialog();
		dialog.m_Locker = locker;
		s_Current = dialog;
		if (!CreateByPreset(preset, dialog))
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! A preset made with new gets no attribute defaults (comment at SCR_ConfigurableDialogUI.c:617): all set here.
	//! The label is set after creation (FindButton), the preset's label is protected.
	protected static SCR_ConfigurableDialogUiButtonPreset NewButton(string tag, string action, EConfigurableDialogUiButtonAlign align)
	{
		SCR_ConfigurableDialogUiButtonPreset button = new SCR_ConfigurableDialogUiButtonPreset();
		button.m_sTag = tag;
		button.m_sActionName = action;
		button.m_eAlign = align;
		button.m_bShowButton = true;
		button.m_sSoundHovered = SCR_SoundEvent.SOUND_FE_BUTTON_HOVER;
		button.m_sSoundClicked = SCR_SoundEvent.CLICK;
		return button;
	}

	//------------------------------------------------------------------------------------------------
	//! Answer to QM_RequestPreview (QM_PlayerController)
	static void OnPreview(int slot, string name, int cost, string items)
	{
		if (s_Current)
			s_Current.ReceivePreview(slot, name, cost, items);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		Widget root = GetRootWidget();

		// Wider than the vanilla 560 (SizeBase and TitleSize in ConfigurableDialog.layout)
		SizeLayoutWidget sizeBase = SizeLayoutWidget.Cast(root.FindAnyWidget("SizeBase"));
		if (sizeBase)
			sizeBase.SetWidthOverride(WIDTH);

		SizeLayoutWidget titleSize = SizeLayoutWidget.Cast(root.FindAnyWidget("TitleSize"));
		if (titleSize)
			titleSize.SetWidthOverride(WIDTH - 100);

		SCR_InputButtonComponent cancel = FindButton(BUTTON_CANCEL);
		if (cancel)
			cancel.SetLabel(QM_Text.Get("QM_LockerMenu_Close"));

		BuildContent(root.FindAnyWidget("ContentLayoutContainer"));
		UpdateTakeButton();

		// Focus the first loadout once the layout exists; the preview follows the focus
		GetGame().GetCallqueue().CallLater(FocusFirst, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildContent(Widget container)
	{
		if (!container)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		Color white = Color.FromInt(Color.WHITE);

		Widget row = workspace.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, container);
		AlignableSlot.SetHorizontalAlign(row, LayoutHorizontalAlign.Stretch);
		AlignableSlot.SetVerticalAlign(row, LayoutVerticalAlign.Stretch);

		// Left: one button per offered loadout (at most 12, locker.slots)
		SizeLayoutWidget listSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, row));
		listSize.EnableWidthOverride(true);
		listSize.SetWidthOverride(LIST_WIDTH);
		listSize.EnableHeightOverride(true);
		listSize.SetHeightOverride(HEIGHT);
		Widget list = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, listSize);

		int count = QM_ClientState.GetOfferCount(m_Locker);
		for (int slot = 0; slot < count; slot++)
		{
			Widget button = workspace.CreateWidgets(QM_ArsenalSearchBar.BUTTON_LAYOUT, list);
			if (!button)
				continue;

			LayoutSlot.SetPadding(button, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING, BUTTON_PADDING);
			LayoutSlot.SetHorizontalAlign(button, LayoutHorizontalAlign.Stretch);
			m_aButtons.Insert(button);

			SCR_ButtonTextComponent comp = SCR_ButtonTextComponent.Cast(button.FindHandler(SCR_ButtonTextComponent));
			if (!comp)
				continue;

			comp.SetText(QM_ClientState.GetOfferName(m_Locker, slot));
			comp.SetToggleable(true);
			comp.SetToggled(false, false, false, true);
			comp.m_OnClicked.Insert(OnLoadoutClicked);
			comp.m_OnFocus.Insert(OnLoadoutFocused);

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

		// Right: the item list, scrollable for big loadouts
		SizeLayoutWidget itemsSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, row));
		LayoutSlot.SetPadding(itemsSize, COLUMN_GAP, 0, 0, 0);
		LayoutSlot.SetSizeMode(itemsSize, LayoutSizeMode.Fill);
		itemsSize.EnableHeightOverride(true);
		itemsSize.SetHeightOverride(HEIGHT);
		Widget scroll = workspace.CreateWidget(WidgetType.ScrollLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, itemsSize);
		AlignableSlot.SetHorizontalAlign(scroll, LayoutHorizontalAlign.Stretch);
		AlignableSlot.SetVerticalAlign(scroll, LayoutVerticalAlign.Stretch);
		m_wItems = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, scroll);
		AlignableSlot.SetHorizontalAlign(m_wItems, LayoutHorizontalAlign.Stretch);
	}

	//------------------------------------------------------------------------------------------------
	protected void FocusFirst()
	{
		if (m_aButtons.IsEmpty())
			return;

		GetGame().GetWorkspace().SetFocusedWidget(m_aButtons[0]);
		// Mouse players get no focus event: select directly
		Select(0);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLoadoutFocused(Widget button)
	{
		Select(m_aButtons.Find(button));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLoadoutClicked(SCR_ButtonBaseComponent comp)
	{
		// The click toggles the button by itself; Select sets every button again
		Select(m_aButtons.Find(comp.GetRootWidget()));
	}

	//------------------------------------------------------------------------------------------------
	protected void Select(int slot)
	{
		if (slot < 0 || slot >= m_aButtons.Count())
			return;

		foreach (int i, Widget button : m_aButtons)
		{
			SCR_ButtonTextComponent comp = SCR_ButtonTextComponent.Cast(button.FindHandler(SCR_ButtonTextComponent));
			if (comp)
				comp.SetToggled(i == slot, true, false);
		}

		if (slot == m_iSelected)
			return;

		m_iSelected = slot;
		UpdateTakeButton();

		QM_LockerPreview preview = m_mPreviews.Get(slot);
		if (preview)
		{
			ShowPreview(preview);
			return;
		}

		ShowLines({QM_Text.Get("QM_LockerMenu_Loading")});
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestPreview(m_Locker, slot);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReceivePreview(int slot, string name, int cost, string items)
	{
		QM_LockerPreview preview = new QM_LockerPreview();
		preview.m_iCost = cost;
		preview.m_sItems = items;
		preview.m_bFound = !name.IsEmpty();
		m_mPreviews.Set(slot, preview);

		if (slot == m_iSelected)
			ShowPreview(preview);
	}

	//------------------------------------------------------------------------------------------------
	//! Cost first, then the items group by group in the order of the arsenal filter: "2× M16A2 magazine"
	protected void ShowPreview(notnull QM_LockerPreview preview)
	{
		array<string> lines = {};
		if (!preview.m_bFound)
		{
			lines.Insert(QM_Text.Get("QM_Locker_NotFound"));
			ShowLines(lines);
			return;
		}

		if (preview.m_iCost > 0)
			lines.Insert(QM_Text.Get("QM_LockerMenu_Cost", preview.m_iCost.ToString()));
		else if (preview.m_iCost == 0)
			lines.Insert(QM_Text.Get("QM_LockerMenu_Free"));

		array<ResourceName> prefabs = {};
		array<int> counts = {};
		QM_LoadoutItems.Decode(preview.m_sItems, prefabs, counts);
		if (prefabs.IsEmpty())
		{
			lines.Insert(QM_Text.Get("QM_LockerMenu_Empty"));
			ShowLines(lines);
			return;
		}

		array<string> itemGroups = {};
		foreach (ResourceName prefab : prefabs)
		{
			itemGroups.Insert(QM_ArsenalFilter.GroupOf(prefab));
		}

		array<string> groups = {};
		QM_ArsenalFilter.GetGroups(groups);
		foreach (string group : groups)
		{
			bool first = true;
			foreach (int i, ResourceName prefab : prefabs)
			{
				if (itemGroups[i] != group)
					continue;

				if (first)
				{
					// HEADING marks a group name (ShowLines)
					lines.Insert(HEADING + QM_Text.Get("QM_Filter_" + group));
					first = false;
				}

				lines.Insert(string.Format("%1× %2", counts[i], QM_ArsenalFilter.DisplayNameOf(prefab)));
			}
		}

		ShowLines(lines);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowLines(notnull array<string> lines)
	{
		if (!m_wItems)
			return;

		while (m_wItems.GetChildren())
		{
			m_wItems.GetChildren().RemoveFromHierarchy();
		}

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		foreach (int i, string line : lines)
		{
			TextWidget text = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, m_wItems));
			if (!text)
				continue;

			if (!line.StartsWith(HEADING))
			{
				text.SetText(line);
				continue;
			}

			// Group names in the vanilla accent colour (UIColors.CONTRAST_COLOR, as SCR_ConfigurableDialogUi.SetStyle)
			text.SetText(line.Substring(HEADING.Length(), line.Length() - HEADING.Length()));
			text.SetColor(Color.FromInt(UIColors.CONTRAST_COLOR.PackToInt()));
			if (i > 0)
				LayoutSlot.SetPadding(text, 0, GROUP_GAP, 0, 0);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "Take loadout", with the seconds left during the cooldown; disabled then and while nothing is selected
	protected void UpdateTakeButton()
	{
		SCR_InputButtonComponent take = FindButton(BUTTON_CONFIRM);
		if (!take)
			return;

		int left = QM_ClientState.GetCooldownLeftSec();
		string label = QM_Text.Get("QM_LockerMenu_Take");
		if (left > 0)
			label += " " + QM_Text.Get("QM_Locker_WaitSuffix", left.ToString());

		take.SetLabel(label);
		take.SetEnabled(left == 0 && m_iSelected >= 0);
		m_iShownCooldown = left;
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		if (QM_ClientState.GetCooldownLeftSec() != m_iShownCooldown)
			UpdateTakeButton();

		// Close when the player dies, walks away or the locker is gone
		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!m_Locker || !user || user.GetCharacterController().IsDead() || vector.Distance(user.GetOrigin(), m_Locker.GetOrigin()) > REACH_M)
			Close();
	}

	//------------------------------------------------------------------------------------------------
	//! "Take loadout" (Enter, gamepad A): the server checks everything again (QM_LockerService.TakeFromMenu)
	override protected void OnConfirm()
	{
		if (m_iSelected < 0 || QM_ClientState.GetCooldownLeftSec() > 0)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestTake(m_Locker, m_iSelected, QM_ClientState.GetOfferName(m_Locker, m_iSelected));

		m_OnConfirm.Invoke(this);
		Close();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();
		GetGame().GetCallqueue().Remove(FocusFirst);
		if (s_Current == this)
			s_Current = null;
	}
}

//! One answer of the server for the locker menu
class QM_LockerPreview
{
	int m_iCost = -1;
	string m_sItems;
	bool m_bFound;
}
