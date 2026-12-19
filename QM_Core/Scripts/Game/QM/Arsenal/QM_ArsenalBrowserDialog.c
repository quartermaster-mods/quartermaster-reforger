//! The arsenal browser on the Game Master's machine (design: Arsenal browser). A vanilla configurable dialog built in
//! script like the locker menu, no own layout. Four levels: the factions of the mission, the mods with items for that faction,
//! the crate categories, the items of a category (Ben, 10 December 2026; faction first since 18 December 2026). On the
//! first level E/RB (MenuTabRight) switches to Mod > Faction and back (Ben, 19 December 2026). The client builds the list from its own item database
//! (QM_ArsenalBrowser.GetItems, the same on the server); the server answers with the counts per mod of the open
//! faction, the item states of the open mod and faction, and why a switched-on item is still off.
//!
//! Controls (vanilla menu actions, chimeraInputCommon.conf: MenuUp :1446, MenuDown :1472, MenuLeft :1356,
//! MenuRight :1393, all with repeat): up/down select, left/right a page, A (DialogConfirm) opens a level or switches
//! the item, X (MenuRefresh) switches the mod for the faction or the category, Y (MenuFavourite) the target, R3/V
//! (MenuDelete) back to the whitelist's default, B (MenuBack) one level back or close. X/Menu (MenuFilter,
//! chimeraInputCommon.conf:3665) opens the search: the vanilla search box (WLib_EditBoxSearch.layout, as the arsenal
//! search QM_ArsenalSearchBar). A search text in a category filters its items; on the category list it lists the
//! matching items of the whole mod. R then switches all items found.
class QM_ArsenalBrowserDialog : SCR_ConfigurableDialogUi
{
	protected static QM_ArsenalBrowserDialog s_Current;

	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName TEXT_LAYOUT = "{3FF33FC224E0C76C}UI/layouts/WidgetLibrary/RichTextWidgets/RichText_BodySmall.layout";
	//! The vanilla inventory slot (SCR_InventorySlotUI.c SLOT_LAYOUT_1x1) with its ItemPreviewWidget "item": the
	//! item looks as in the arsenal. 66 px per cell as in the layout, scaled up by a ScaleWidget.
	protected static const ResourceName SLOT_LAYOUT = "{F437ACE2BD5F11E2}UI/layouts/Menus/Inventory/InventoryItemSlot.layout";
	protected static const float SLOT_CELL = 66;
	protected static const ResourceName PREVIEW_MANAGER = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";

	protected static const float WIDTH = 1200;
	//! Preview box; its height follows the item's inventory slot size (1x1, 2x1, 2x2, 3x3) as the arsenal slots do
	protected static const float PREVIEW_WIDTH = 380;
	protected static const int ROWS = 16;

	//! Faction > Mod > Category > Item, or Mod > Faction with the view switch (Ben, 18 and 19 December 2026): the first
	//! two levels list factions and mods in the chosen order (IsFactionList, IsModList)
	protected static const int LEVEL_FIRST = 0;
	protected static const int LEVEL_SECOND = 1;
	protected static const int LEVEL_GROUPS = 2;
	protected static const int LEVEL_ITEMS = 3;

	protected static const string BUTTON_ALL = "qm_all";
	protected static const string BUTTON_TARGET = "qm_target";
	protected static const string BUTTON_DEFAULT = "qm_default";
	protected static const string BUTTON_SEARCH = "qm_search";
	//! On the first level: Faction > Mod or Mod > Faction (MenuTabRight, E or RB; chimeraInputCommon.conf:1829)
	protected static const string BUTTON_VIEW = "qm_view";
	//! V held (MenuUnsubscribeAll: V and R3 with InputFilterHoldOnce 750 ms in DialogContext, chimeraInputCommon.conf:4336
	//! and 10084; MenuDelete is a click filter, :4286, so a long press does not also reset the single item)
	protected static const string BUTTON_DEFAULT_ALL = "qm_default_all";
	protected static const ResourceName SEARCH_LAYOUT = "{67B4F07635959DC7}UI/layouts/WidgetLibrary/EditBox/WLib_EditBoxSearch.layout";

	//! Faction keys of the mission, playable ones first
	protected ref array<string> m_aFactions = {};
	//! The faction opened on the faction level
	protected string m_sFaction;
	protected ref array<string> m_aTargets = {QM_ArsenalBrowser.EVERYONE};
	protected int m_iTarget;
	//! The target to select once the targets arrive (role manager: the role's profile)
	protected static string s_sFirstTarget;

	//! Every catalogued item, sorted by mod, group and path
	protected ref array<ResourceName> m_aItems = {};
	//! Mods in list order and their item counts, from the local list
	protected ref array<string> m_aMods = {};
	protected ref map<string, int> m_mModTotal = new map<string, int>();
	//! View Mod > Faction; kept while the game runs, so the browser opens the way it was left
	protected static bool s_bModFirst;
	//! Counts per mod of the summary's faction
	protected string m_sSummaryFaction;
	//! Counts per faction of the summary's mod (view Mod > Faction, ACTION_SUMMARY_MOD)
	protected string m_sSummaryMod;
	protected ref map<string, int> m_mFactionOn = new map<string, int>();
	protected ref map<string, int> m_mFactionTotal = new map<string, int>();
	protected ref map<string, int> m_mFactionSwitchedOn = new map<string, int>();
	//! Switches staged on the server, not saved yet (review page); sent with every summary
	protected int m_iStaged;
	protected ref map<string, int> m_mModOn = new map<string, int>();
	protected ref map<string, int> m_mModCountTotal = new map<string, int>();
	protected ref map<string, int> m_mModSwitchedOn = new map<string, int>();
	//! GUID -> state character of the open mod and faction (QM_ArsenalBrowser.STATE_*), keyed "mod|faction"
	protected ref map<string, string> m_mStates = new map<string, string>();
	protected string m_sStatesKey;
	//! GUID -> why the switched-on item is still off (ACTION_WHY), for the open faction and target
	protected ref map<string, string> m_mWhy = new map<string, string>();

	protected int m_iLevel;
	protected string m_sMod;
	protected string m_sGroup;
	//! The rows of the current level: mod IDs, group keys or prefabs
	protected ref array<string> m_aRows = {};
	protected ref array<int> m_aSelected = {0, 0, 0, 0};
	protected bool m_bWaiting;

	protected TextWidget m_wHeader;
	protected TextWidget m_wPath;
	//! What the chosen target does (faction arsenal or one role)
	protected TextWidget m_wHint;
	protected Widget m_wPreviewBox;
	protected SizeLayoutWidget m_wPreviewSize;
	protected SizeLayoutWidget m_wSlotRoot;
	protected ItemPreviewWidget m_wPreview;
	protected TextWidget m_wPreviewName;
	protected TextWidget m_wPreviewWhy;
	protected ResourceName m_sPreviewed;
	protected ref array<TextWidget> m_aRowWidgets = {};
	//! Search box and its text in lower case; while typing, the list keys (W, S, R, V ...) do nothing
	protected SCR_EditBoxComponent m_Search;
	protected Widget m_wSearch;
	protected string m_sSearch;
	protected bool m_bWriting;
	//! Result of the last held V, shown in the path line until the next key
	protected string m_sNotice;
	//! Display names that two items of the open category share
	protected ref set<string> m_aDuplicateNames = new set<string>();

	//------------------------------------------------------------------------------------------------
	//! The next Open() starts with this profile as target (role manager)
	static void SetFirstTarget(string profileId)
	{
		s_sFirstTarget = profileId;
	}

	//------------------------------------------------------------------------------------------------
	//! Opens the browser (client, from QM_ConfigDialog)
	static void Open()
	{
		if (s_Current)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_ArsenalBrowser";
		preset.m_sTitle = QM_Text.Get("QM_Browser_Title");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_TARGET, "MenuFavourite", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_DEFAULT, "MenuDelete", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_DEFAULT_ALL, "MenuUnsubscribeAll", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_SEARCH, "MenuFilter", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_VIEW, "MenuTabRight", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_ALL, "MenuRefresh", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_ArsenalBrowserDialog dialog = new QM_ArsenalBrowserDialog();
		s_Current = dialog;
		if (!CreateByPreset(preset, dialog))
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Answer of the server (QM_PlayerController.QM_RpcDo_Arsenal)
	static void OnAnswer(int action, string payload)
	{
		if (action == QM_ArsenalBrowser.ACTION_REVIEW)
		{
			QM_ArsenalReviewDialog.OnReview(payload);
			return;
		}

		if (s_Current)
			s_Current.Receive(action, payload);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		Widget root = GetRootWidget();
		SizeLayoutWidget sizeBase = SizeLayoutWidget.Cast(root.FindAnyWidget("SizeBase"));
		if (sizeBase)
			sizeBase.SetWidthOverride(WIDTH);

		SizeLayoutWidget titleSize = SizeLayoutWidget.Cast(root.FindAnyWidget("TitleSize"));
		if (titleSize)
			titleSize.SetWidthOverride(WIDTH - 100);

		SetLabel(BUTTON_DEFAULT, "QM_Browser_Default");
		SetLabel(BUTTON_DEFAULT_ALL, "QM_Browser_DefaultAll");
		SetLabel(BUTTON_ALL, "QM_Browser_All");

		ReadFactions();
		QM_ArsenalBrowser.GetItems(m_aItems);
		foreach (ResourceName prefab : m_aItems)
		{
			string mod = QM_ArsenalBrowser.ModOf(prefab);
			if (!m_mModTotal.Contains(mod))
				m_aMods.Insert(mod);

			m_mModTotal.Set(mod, m_mModTotal.Get(mod) + 1);
		}

		BuildContent(root.FindAnyWidget("ContentLayoutContainer"));

		InputManager input = GetGame().GetInputManager();
		input.AddActionListener("MenuUp", EActionTrigger.DOWN, OnUp);
		input.AddActionListener("MenuDown", EActionTrigger.DOWN, OnDown);
		input.AddActionListener("MenuLeft", EActionTrigger.DOWN, OnPageUp);
		input.AddActionListener("MenuRight", EActionTrigger.DOWN, OnPageDown);

		Request(QM_ArsenalBrowser.ACTION_TARGETS, string.Empty, string.Empty);
		// Switches staged earlier (the browser was closed with "Back" on the review page)
		if (!s_bModFirst && m_aFactions.IsIndexValid(m_aSelected[LEVEL_FIRST]))
			Request(QM_ArsenalBrowser.ACTION_SUMMARY, m_aFactions[m_aSelected[LEVEL_FIRST]], string.Empty);

		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		GetGame().GetCallqueue().Remove(EndWriting);
		InputManager input = GetGame().GetInputManager();
		input.RemoveActionListener("MenuUp", EActionTrigger.DOWN, OnUp);
		input.RemoveActionListener("MenuDown", EActionTrigger.DOWN, OnDown);
		input.RemoveActionListener("MenuLeft", EActionTrigger.DOWN, OnPageUp);
		input.RemoveActionListener("MenuRight", EActionTrigger.DOWN, OnPageDown);

		super.OnMenuClose();
		if (s_Current == this)
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every faction of the mission, playable ones (SCR_Faction.IsPlayable, SCR_Faction.c:342) first: in a Game Master
	//! scenario none may be playable yet. The local player's faction is selected first.
	protected void ReadFactions()
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return;

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		array<string> others = {};
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			if (scrFaction.IsPlayable())
				m_aFactions.Insert(faction.GetFactionKey());
			else
				others.Insert(faction.GetFactionKey());
		}

		foreach (string key : others)
			m_aFactions.Insert(key);

		SelectOwnFaction(LEVEL_FIRST);
	}

	//------------------------------------------------------------------------------------------------
	//! Selects the player's faction on the faction list at this level
	protected void SelectOwnFaction(int level)
	{
		SCR_Faction own = QM_RuleEngine.FactionOf(SCR_PlayerController.GetLocalControlledEntity());
		if (own)
			m_aSelected[level] = Math.Max(m_aFactions.Find(own.GetFactionKey()), 0);
		else
			m_aSelected[level] = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFactionList()
	{
		return (m_iLevel == LEVEL_FIRST && !s_bModFirst) || (m_iLevel == LEVEL_SECOND && s_bModFirst);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsModList()
	{
		return (m_iLevel == LEVEL_FIRST && s_bModFirst) || (m_iLevel == LEVEL_SECOND && !s_bModFirst);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildContent(Widget container)
	{
		if (!container)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		Color white = Color.FromInt(Color.WHITE);
		Widget page = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, container);
		AlignableSlot.SetHorizontalAlign(page, LayoutHorizontalAlign.Stretch);

		// Header: the target (Y)
		m_wHeader = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, page));
		if (m_wHeader)
		{
			AlignableSlot.SetHorizontalAlign(m_wHeader, LayoutHorizontalAlign.Center);
			m_wHeader.SetColor(Color.FromInt(UIColors.CONTRAST_COLOR.PackToInt()));
			LayoutSlot.SetPadding(m_wHeader, 0, 0, 0, 4);
		}

		m_wHint = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, page));
		if (m_wHint)
		{
			AlignableSlot.SetHorizontalAlign(m_wHint, LayoutHorizontalAlign.Center);
			m_wHint.SetOpacity(0.7);
			LayoutSlot.SetPadding(m_wHint, 0, 0, 0, 8);
		}

		m_wSearch = workspace.CreateWidgets(SEARCH_LAYOUT, page);
		if (m_wSearch)
		{
			LayoutSlot.SetPadding(m_wSearch, 0, 0, 0, 6);
			m_Search = SCR_EditBoxComponent.Cast(m_wSearch.FindHandler(SCR_EditBoxComponent));
			if (m_Search)
			{
				m_Search.SetPlaceholderText(QM_Text.Get("QM_Browser_SearchHint"));
				m_Search.m_OnTextChange.Insert(OnSearchText);
				m_Search.m_OnWriteModeEnter.Insert(OnSearchWriteEnter);
				m_Search.m_OnWriteModeLeave.Insert(OnSearchWriteLeave);
			}
		}

		m_wPath = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, page));
		if (m_wPath)
			LayoutSlot.SetPadding(m_wPath, 0, 0, 0, 6);

		// Body: the list left, the preview of the selected item right
		Widget body = workspace.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, page);
		LayoutSlot.SetHorizontalAlign(body, LayoutHorizontalAlign.Stretch);
		Widget list = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, body);
		LayoutSlot.SetSizeMode(list, LayoutSizeMode.Fill);
		LayoutSlot.SetVerticalAlign(list, LayoutVerticalAlign.Top);
		for (int i = 0; i < ROWS; i++)
		{
			TextWidget row = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, list));
			if (row)
				m_aRowWidgets.Insert(row);
		}

		m_wPreviewBox = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, body);
		LayoutSlot.SetPadding(m_wPreviewBox, 24, 0, 0, 0);
		LayoutSlot.SetVerticalAlign(m_wPreviewBox, LayoutVerticalAlign.Top);
		m_wPreviewSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, m_wPreviewBox));
		m_wPreviewSize.EnableWidthOverride(true);
		m_wPreviewSize.SetWidthOverride(PREVIEW_WIDTH);
		m_wPreviewSize.EnableHeightOverride(true);
		m_wPreviewSize.SetHeightOverride(PREVIEW_WIDTH);
		Widget scale = workspace.CreateWidget(WidgetType.ScaleWidgetTypeID, WidgetFlags.VISIBLE, white, 0, m_wPreviewSize);
		AlignableSlot.SetHorizontalAlign(scale, LayoutHorizontalAlign.Stretch);
		AlignableSlot.SetVerticalAlign(scale, LayoutVerticalAlign.Stretch);
		m_wSlotRoot = SizeLayoutWidget.Cast(workspace.CreateWidgets(SLOT_LAYOUT, scale));
		if (m_wSlotRoot)
		{
			AlignableSlot.SetHorizontalAlign(m_wSlotRoot, LayoutHorizontalAlign.Center);
			AlignableSlot.SetVerticalAlign(m_wSlotRoot, LayoutVerticalAlign.Center);
			m_wSlotRoot.EnableMaxDesiredWidth(false);
			m_wSlotRoot.EnableMaxDesiredHeight(false);
			m_wPreview = ItemPreviewWidget.Cast(m_wSlotRoot.FindAnyWidget("item"));
			if (m_wPreview)
				m_wPreview.SetVisible(true);

			// The stack count shows "0" until the inventory fills it
			Widget stack = m_wSlotRoot.FindAnyWidget("stackNumber");
			if (stack)
				stack.SetVisible(false);
		}

		SizeLayoutWidget nameSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, m_wPreviewBox));
		nameSize.EnableWidthOverride(true);
		nameSize.SetWidthOverride(PREVIEW_WIDTH);
		m_wPreviewName = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, nameSize));

		SizeLayoutWidget whySize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, m_wPreviewBox));
		whySize.EnableWidthOverride(true);
		whySize.SetWidthOverride(PREVIEW_WIDTH);
		LayoutSlot.SetPadding(whySize, 0, 6, 0, 0);
		m_wPreviewWhy = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, whySize));
		m_wPreviewBox.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	//! The selected item in the preview (ItemPreviewManagerEntity.SetPreviewItemFromPrefab,
	//! generated/InventorySystem/ItemPreviewManagerEntity.c:21, as SCR_LoadoutPreviewComponent.c:179); the manager is
	//! spawned locally as in the locker menu. Hidden on the mod and category lists.
	protected void UpdatePreview()
	{
		if (!m_wPreviewBox)
			return;

		ResourceName prefab;
		if (m_iLevel == LEVEL_ITEMS)
			prefab = SelectedRow();

		m_wPreviewBox.SetVisible(!prefab.IsEmpty());
		if (prefab.IsEmpty())
			return;

		// Why a switched-on item is still off: asked once per item, faction and target
		if (m_wPreviewWhy)
		{
			string why;
			if (StateOf(prefab) == QM_ArsenalBrowser.STATE_BLOCKED)
			{
				string guid = QM_LoadoutApplier.ToGuid(prefab);
				if (!m_mWhy.Find(guid, why))
				{
					m_mWhy.Set(guid, "…");
					why = "…";
					Request(QM_ArsenalBrowser.ACTION_WHY, m_sFaction, guid);
				}

				// "#key|param|param" from the server (QM_ArsenalBrowser.WhyOff)
				if (why.StartsWith("#"))
				{
					array<string> parts = {};
					why.Substring(1, why.Length() - 1).Split("|", parts, false);
					parts.Resize(3);
					why = QM_Text.Get(parts[0], parts[1], parts[2]);
				}

				if (!why.IsEmpty())
					why = QM_Text.Get("QM_Browser_BlockedBy", why);
			}

			m_wPreviewWhy.SetText(why);
		}

		if (prefab == m_sPreviewed)
			return;

		m_sPreviewed = prefab;
		if (m_wPreviewName)
			m_wPreviewName.SetText(FilePath.StripExtension(FilePath.StripPath(prefab)));

		// The render attributes of an item are made for its inventory slot, so the slot takes the item's size as in
		// SCR_InventorySlotUI.SetSlotSize (SCR_InventorySlotUI.c:138-149; SCR_ItemAttributeCollection.m_Size :4-5)
		int columns = 1;
		int rows = 1;
		switch (SlotSizeOf(prefab))
		{
			case ESlotSize.SLOT_2x1: { columns = 2; break; }
			case ESlotSize.SLOT_2x2: { columns = 2; rows = 2; break; }
			case ESlotSize.SLOT_3x3: { columns = 3; rows = 3; break; }
		}

		if (m_wSlotRoot)
		{
			m_wSlotRoot.SetWidthOverride(columns * SLOT_CELL);
			m_wSlotRoot.SetHeightOverride(rows * SLOT_CELL);
		}

		if (m_wPreviewSize)
			m_wPreviewSize.SetHeightOverride(PREVIEW_WIDTH * rows / columns);

		if (!m_wPreview)
			return;

		ChimeraWorld world = GetGame().GetWorld();
		ItemPreviewManagerEntity manager = world.GetItemPreviewManager();
		if (!manager)
		{
			Resource managerResource = Resource.Load(PREVIEW_MANAGER);
			if (managerResource.IsValid())
				GetGame().SpawnEntityPrefabLocal(managerResource, world);

			manager = world.GetItemPreviewManager();
			if (!manager)
				return;
		}

		// Empty first, so a slow render of the previous item never shows under the new name
		manager.SetPreviewItem(m_wPreview, null);
		manager.SetPreviewItemFromPrefab(m_wPreview, prefab, null, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Inventory slot size of the prefab (ESlotSize), read from its InventoryItemComponent's attributes as
	//! QM_ArsenalFilter.ReadName reads the display name; the attribute's default is 2x1
	protected static int SlotSizeOf(ResourceName prefab)
	{
		int size = ESlotSize.SLOT_2x1;
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return size;

		IEntityComponentSource item = SCR_ComponentHelper.GetInventoryItemComponentSource(resource.GetResource().ToEntitySource());
		if (!item)
			return size;

		BaseContainer attributes = item.GetObject("Attributes");
		if (attributes)
			attributes.Get("m_Size", size);

		return size;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetLabel(string tag, string key, string param = string.Empty)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (button)
			button.SetLabel(QM_Text.Get(key, param));
	}

	//================================================================================================
	// Server
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected string GetTarget()
	{
		if (!m_aTargets.IsIndexValid(m_iTarget))
			return QM_ArsenalBrowser.EVERYONE;

		return m_aTargets[m_iTarget];
	}

	//------------------------------------------------------------------------------------------------
	protected void Request(int action, string factionKey, string arg)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestArsenal(action, factionKey, GetTarget(), arg);
	}

	//------------------------------------------------------------------------------------------------
	//! What the open level needs from the server: the counts per mod of the open faction, the states of the open
	//! mod and faction
	protected void RequestOpen()
	{
		m_mWhy.Clear();
		if (m_iLevel == LEVEL_FIRST)
			return;

		m_bWaiting = true;
		if (m_iLevel == LEVEL_SECOND && s_bModFirst)
		{
			m_sSummaryMod = string.Empty;
			Request(QM_ArsenalBrowser.ACTION_SUMMARY_MOD, string.Empty, m_sMod);
			return;
		}

		m_sSummaryFaction = string.Empty;
		Request(QM_ArsenalBrowser.ACTION_SUMMARY, m_sFaction, string.Empty);
		if (m_iLevel >= LEVEL_GROUPS)
		{
			m_sStatesKey = string.Empty;
			Request(QM_ArsenalBrowser.ACTION_STATES, m_sFaction, m_sMod);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasOpenStates()
	{
		return m_sStatesKey == m_sMod + "|" + m_sFaction;
	}

	//------------------------------------------------------------------------------------------------
	protected void Receive(int action, string payload)
	{
		switch (action)
		{
			case QM_ArsenalBrowser.ACTION_TARGETS:
			{
				m_aTargets.Clear();
				m_aTargets.Insert(QM_ArsenalBrowser.EVERYONE);
				array<string> ids = {};
				payload.Split("\n", ids, true);
				foreach (string id : ids)
					m_aTargets.Insert(id);

				if (!s_sFirstTarget.IsEmpty())
				{
					m_iTarget = Math.Max(m_aTargets.Find(s_sFirstTarget), 0);
					s_sFirstTarget = string.Empty;
				}

				break;
			}

			case QM_ArsenalBrowser.ACTION_SUMMARY:
			{
				m_mModOn.Clear();
				m_mModCountTotal.Clear();
				m_mModSwitchedOn.Clear();
				array<string> lines = {};
				payload.Split("\n", lines, false);
				if (lines.IsEmpty())
					return;

				array<string> head = {};
				lines[0].Split("|", head, false);
				m_sSummaryFaction = head[0];
				if (head.Count() > 1)
					m_iStaged = head[1].ToInt();

				for (int l = 1; l < lines.Count(); l++)
				{
					array<string> parts = {};
					lines[l].Split("|", parts, false);
					if (parts.Count() < 4)
						continue;

					m_mModOn.Set(parts[0], parts[1].ToInt());
					m_mModCountTotal.Set(parts[0], parts[2].ToInt());
					m_mModSwitchedOn.Set(parts[0], parts[3].ToInt());
				}

				m_bWaiting = m_iLevel >= LEVEL_GROUPS && !HasOpenStates();
				// A switch on the faction list (view Mod > Faction) answers with the counts per mod: ask for the
				// counts per faction again
				if (m_iLevel == LEVEL_SECOND && s_bModFirst)
				{
					m_bWaiting = true;
					Request(QM_ArsenalBrowser.ACTION_SUMMARY_MOD, string.Empty, m_sMod);
				}

				break;
			}

			case QM_ArsenalBrowser.ACTION_SUMMARY_MOD:
			{
				m_mFactionOn.Clear();
				m_mFactionTotal.Clear();
				m_mFactionSwitchedOn.Clear();
				array<string> modLines = {};
				payload.Split("\n", modLines, false);
				if (modLines.IsEmpty())
					return;

				array<string> modHead = {};
				modLines[0].Split("|", modHead, false);
				m_sSummaryMod = modHead[0];
				if (modHead.Count() > 1)
					m_iStaged = modHead[1].ToInt();

				for (int m = 1; m < modLines.Count(); m++)
				{
					array<string> modParts = {};
					modLines[m].Split("|", modParts, false);
					if (modParts.Count() < 4)
						continue;

					m_mFactionOn.Set(modParts[0], modParts[1].ToInt());
					m_mFactionTotal.Set(modParts[0], modParts[2].ToInt());
					m_mFactionSwitchedOn.Set(modParts[0], modParts[3].ToInt());
				}

				m_bWaiting = false;
				break;
			}

			case QM_ArsenalBrowser.ACTION_STATES:
			{
				int split = payload.IndexOf("\n");
				if (split < 0)
					return;

				m_sStatesKey = payload.Substring(0, split);
				m_mStates.Clear();
				m_mWhy.Clear();
				for (int i = split + 1; i + 17 <= payload.Length(); i += 17)
					m_mStates.Set(payload.Substring(i, 16), payload.Substring(i + 16, 1));

				m_bWaiting = false;
				break;
			}

			case QM_ArsenalBrowser.ACTION_WHY:
			{
				int whySplit = payload.IndexOf("\n");
				if (whySplit < 0)
					return;

				m_mWhy.Set(QM_Str.Slice(payload, 0, whySplit), QM_Str.Tail(payload, whySplit + 1));
				break;
			}
		}

		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	//! Sends a new state for the prefabs of the open mod in a faction; the server answers with the counts per faction
	//! and the states of the mod in that faction
	protected void SendSet(string state, notnull array<ResourceName> prefabs, string factionKey)
	{
		if (prefabs.IsEmpty())
			return;

		string guids;
		foreach (int i, ResourceName prefab : prefabs)
		{
			if (i > 0)
				guids += ",";

			guids += QM_LoadoutApplier.ToGuid(prefab);
		}

		m_bWaiting = true;
		m_sFaction = factionKey;
		Request(QM_ArsenalBrowser.ACTION_SET, factionKey, string.Format("%1\n%2\n%3", m_sMod, state, guids));
		Refresh();
	}

	//================================================================================================
	// List
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Items of a mod, of a group if one is given
	protected void ItemsOf(string mod, string group, notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Clear();
		foreach (ResourceName prefab : m_aItems)
		{
			if (QM_ArsenalBrowser.ModOf(prefab) != mod)
				continue;

			if (!group.IsEmpty() && QM_ArsenalFilter.GroupOf(prefab) != group)
				continue;

			outPrefabs.Insert(prefab);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasOwnRule(ResourceName prefab)
	{
		string state = StateOf(prefab);
		return state == QM_ArsenalBrowser.STATE_ON || state == QM_ArsenalBrowser.STATE_OFF || state == QM_ArsenalBrowser.STATE_BLOCKED || state == QM_ArsenalBrowser.STATE_MISSING || IsStaged(state);
	}

	//------------------------------------------------------------------------------------------------
	//! A switch that is not saved yet (review page)
	protected static bool IsStaged(string state)
	{
		return state == QM_ArsenalBrowser.STATE_STAGED_ON || state == QM_ArsenalBrowser.STATE_STAGED_OFF || state == QM_ArsenalBrowser.STATE_STAGED_DEFAULT;
	}

	//------------------------------------------------------------------------------------------------
	protected string StateOf(ResourceName prefab)
	{
		if (!HasOpenStates() || m_sMod != QM_ArsenalBrowser.ModOf(prefab))
			return string.Empty;

		return m_mStates.Get(QM_LoadoutApplier.ToGuid(prefab));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOn(string state)
	{
		return state == QM_ArsenalBrowser.STATE_ON || state == QM_ArsenalBrowser.STATE_ON_DEFAULT || state == QM_ArsenalBrowser.STATE_STAGED_ON;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountOn(notnull array<ResourceName> prefabs, out int on, out int known, out int switchedOn)
	{
		on = 0;
		known = 0;
		switchedOn = 0;
		foreach (ResourceName prefab : prefabs)
		{
			string state = StateOf(prefab);
			if (state.IsEmpty())
				continue;

			known++;
			if (IsOn(state))
				on++;

			// An on rule whose item is not in the crate yet counts too, else "all" would send "on" again forever
			if (state == QM_ArsenalBrowser.STATE_ON || state == QM_ArsenalBrowser.STATE_BLOCKED || state == QM_ArsenalBrowser.STATE_MISSING || state == QM_ArsenalBrowser.STATE_STAGED_ON)
				switchedOn++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string Box(int on, int total)
	{
		if (total > 0 && on == total)
			return "[x]";

		if (on > 0)
			return "[-]";

		return "[  ]";
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildRows()
	{
		m_aRows.Clear();
		if (IsFactionList())
		{
			foreach (string key : m_aFactions)
				m_aRows.Insert(key);

			return;
		}

		if (IsModList())
		{
			foreach (string mod : m_aMods)
				m_aRows.Insert(mod);

			return;
		}

		array<ResourceName> prefabs = {};
		ItemsOf(m_sMod, string.Empty, prefabs);
		if (m_iLevel == LEVEL_GROUPS)
		{
			foreach (ResourceName prefab : prefabs)
			{
				string group = QM_ArsenalFilter.GroupOf(prefab);
				if (!m_aRows.Contains(group))
					m_aRows.Insert(group);
			}

			return;
		}

		set<string> names = new set<string>();
		m_aDuplicateNames.Clear();
		array<ResourceName> rows = {};
		foreach (ResourceName item : prefabs)
		{
			// No group: the search over the whole mod
			if (!m_sGroup.IsEmpty() && QM_ArsenalFilter.GroupOf(item) != m_sGroup)
				continue;

			if (!MatchesSearch(item))
				continue;

			rows.Insert(item);
			string itemName = QM_ArsenalFilter.DisplayNameOf(item);
			if (itemName.StartsWith("#"))
				itemName = WidgetManager.Translate(itemName);

			if (names.Contains(itemName))
				m_aDuplicateNames.Insert(itemName);
			else
				names.Insert(itemName);
		}

		// Sorted by origin (Ben, 12 December 2026): the selected faction's own items, then each other faction's
		// items in faction order, then items of no faction; the list order stays within each block
		array<string> blocks = {};
		if (!m_sFaction.IsEmpty())
			blocks.Insert(m_sFaction);

		foreach (string factionKey : m_aFactions)
		{
			if (factionKey != m_sFaction)
				blocks.Insert(factionKey);
		}

		blocks.Insert(string.Empty);
		foreach (string block : blocks)
		{
			foreach (ResourceName row : rows)
			{
				if (FirstOrigin(row) == block)
					m_aRows.Insert(row);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The faction whose block the item sorts into: the selected faction if its catalog lists the item, else the
	//! first mission faction that lists it, else empty (general catalog or a faction outside the mission)
	protected string FirstOrigin(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		if (!info || info.m_aFactions.IsEmpty())
			return string.Empty;

		if (info.m_aFactions.Contains(m_sFaction))
			return m_sFaction;

		foreach (string factionKey : m_aFactions)
		{
			if (info.m_aFactions.Contains(factionKey))
				return factionKey;
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! "  · US, USSR": the factions whose catalogs list the item, empty for general items
	protected static string OriginText(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		if (!info || info.m_aFactions.IsEmpty())
			return string.Empty;

		string text = "  · ";
		foreach (int i, string factionKey : info.m_aFactions)
		{
			if (i > 0)
				text += ", ";

			text += factionKey;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! "1 item" or "N items" (Ben, 19 December 2026)
	protected static string ItemCount(int count)
	{
		if (count == 1)
			return QM_Text.Get("QM_Browser_ItemCountOne");

		return QM_Text.Get("QM_Browser_ItemCount", count.ToString());
	}

	//------------------------------------------------------------------------------------------------
	protected string RowText(string row)
	{
		if (IsFactionList())
		{
			string factionName = FactionName(row);
			// Players cannot join a faction that is not playable (Fsch, 11 December 2026: the admin switched items for
			// "Bundeswehr (BWAR)" while the players were "Bundeswehr (US)")
			SCR_Faction scrFaction = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey(row));
			if (scrFaction && !scrFaction.IsPlayable())
				factionName += "  · " + QM_Text.Get("QM_Browser_NotPlayable");

			// View Mod > Faction: the counts of the open mod for each faction
			if (!s_bModFirst)
				return factionName;

			if (m_sSummaryMod != m_sMod)
				return "…  " + factionName;

			int factionOn = m_mFactionOn.Get(row);
			int factionTotal = m_mFactionTotal.Get(row);
			return string.Format("%1  %2   %3/%4", Box(factionOn, factionTotal), factionName, factionOn, factionTotal);
		}

		if (IsModList())
		{
			string modTitle = QM_ArsenalBrowser.ModTitle(row);
			// View Mod > Faction: no faction chosen yet, the mod's item count
			if (s_bModFirst)
				return string.Format("%1   %2", modTitle, ItemCount(m_mModTotal.Get(row)));

			if (m_sSummaryFaction != m_sFaction)
				return string.Format("…  %1   %2", modTitle, ItemCount(m_mModTotal.Get(row)));

			int modOn = m_mModOn.Get(row);
			int modTotal = m_mModCountTotal.Get(row);
			return string.Format("%1  %2   %3/%4", Box(modOn, modTotal), modTitle, modOn, modTotal);
		}

		if (m_iLevel == LEVEL_GROUPS)
		{
			array<ResourceName> prefabs = {};
			ItemsOf(m_sMod, row, prefabs);
			int on, known, switched;
			CountOn(prefabs, on, known, switched);
			if (known < prefabs.Count())
				return string.Format("…  %1   %2", QM_Text.Get("QM_Filter_" + row), prefabs.Count());

			return string.Format("%1  %2   %3/%4", Box(on, prefabs.Count()), QM_Text.Get("QM_Filter_" + row), on, prefabs.Count());
		}

		string state = StateOf(row);
		string name = QM_ArsenalFilter.DisplayNameOf(row);
		if (name.StartsWith("#"))
			name = WidgetManager.Translate(name);

		string box = "…";
		if (!state.IsEmpty())
		{
			box = "[  ]";
			if (IsOn(state))
				box = "[x]";
			else if (state == QM_ArsenalBrowser.STATE_BLOCKED)
				box = "[!]";
			else if (state == QM_ArsenalBrowser.STATE_MISSING)
				box = "[+]";
			else if (state == QM_ArsenalBrowser.STATE_STAGED_DEFAULT)
				box = "[?]";
		}

		// A rule of the browser (not the whitelist's default) is marked; blocked: on, but a stronger rule wins
		// Two items of the same name: the file name tells them apart
		if (m_aDuplicateNames.Contains(name))
			name += string.Format("  (%1)", FilePath.StripExtension(FilePath.StripPath(row)));

		string mark;
		if (state == QM_ArsenalBrowser.STATE_ON || state == QM_ArsenalBrowser.STATE_OFF)
			mark = "  * " + QM_Text.Get("QM_Browser_OwnRule");
		else if (state == QM_ArsenalBrowser.STATE_BLOCKED)
			mark = "  * " + QM_Text.Get("QM_Browser_Blocked");
		else if (state == QM_ArsenalBrowser.STATE_MISSING)
			mark = "  * " + QM_Text.Get("QM_Browser_Missing", FactionName(m_sFaction));
		else if (IsStaged(state))
			mark = "  * " + QM_Text.Get("QM_Browser_Staged");

		return box + "  " + name + OriginText(row) + mark;
	}

	//------------------------------------------------------------------------------------------------
	protected void Refresh()
	{
		BuildRows();
		int selected = m_aSelected[m_iLevel];
		if (selected >= m_aRows.Count())
			selected = Math.Max(m_aRows.Count() - 1, 0);

		m_aSelected[m_iLevel] = selected;

		// Header: the target
		if (m_wHeader)
			m_wHeader.SetText(TargetName(GetTarget()));

		if (m_wHint)
		{
			if (GetTarget() == QM_ArsenalBrowser.EVERYONE)
				m_wHint.SetText(QM_Text.Get("QM_Browser_EveryoneHint"));
			else
				m_wHint.SetText(QM_Text.Get("QM_Browser_ProfileHint", GetTarget()));
		}

		if (m_wPath)
		{
			string path = QM_Text.Get("QM_Browser_Factions");
			string first = FactionName(m_sFaction);
			string second = QM_ArsenalBrowser.ModTitle(m_sMod);
			if (s_bModFirst)
			{
				path = QM_Text.Get("QM_Browser_Mods");
				first = QM_ArsenalBrowser.ModTitle(m_sMod);
				second = FactionName(m_sFaction);
			}

			if (m_iLevel >= LEVEL_SECOND)
				path += "  >  " + first;

			if (m_iLevel >= LEVEL_GROUPS)
				path += "  >  " + second;

			if (m_iLevel == LEVEL_ITEMS && !m_sGroup.IsEmpty())
				path += "  >  " + QM_Text.Get("QM_Filter_" + m_sGroup);

			if (m_iLevel == LEVEL_ITEMS && !m_sSearch.IsEmpty())
				path += "  >  " + QM_Text.Get("QM_Browser_SearchPath", m_sSearch);

			if (!m_aRows.IsEmpty())
				path += string.Format("   (%1/%2)", selected + 1, m_aRows.Count());

			if (m_bWaiting)
				path += "   …";

			if (!m_sNotice.IsEmpty())
				path += "   –   " + m_sNotice;
			else if (m_iStaged > 0)
				path += "   –   " + QM_Text.Get("QM_Browser_StagedCount", m_iStaged.ToString());

			m_wPath.SetText(path);
		}

		// The visible window keeps the selection in the middle where it can
		int top = Math.Max(0, Math.Min(selected - ROWS / 2, m_aRows.Count() - ROWS));
		Color normal = Color.FromInt(Color.WHITE);
		Color highlight = Color.FromInt(UIColors.CONTRAST_COLOR.PackToInt());
		foreach (int i, TextWidget widget : m_aRowWidgets)
		{
			int index = top + i;
			if (index >= m_aRows.Count())
			{
				widget.SetText(string.Empty);
				if (i == 0 && m_aRows.IsEmpty())
					widget.SetText(QM_Text.Get("QM_LockerMenu_Loading"));

				continue;
			}

			string text = RowText(m_aRows[index]);
			if (index == selected)
			{
				widget.SetText("> " + text);
				widget.SetColor(highlight);
			}
			else
			{
				widget.SetText("   " + text);
				widget.SetColor(normal);
			}
		}

		UpdatePreview();

		// Footer
		SetLabel(BUTTON_TARGET, "QM_Browser_Target", TargetName(GetTarget()));
		if (m_iLevel == LEVEL_ITEMS)
			SetLabel(BUTTON_CONFIRM, "QM_Browser_Switch");
		else
			SetLabel(BUTTON_CONFIRM, "QM_Browser_Open");

		if (m_iLevel == LEVEL_FIRST)
			SetLabel(BUTTON_CANCEL, "QM_LockerMenu_Close");
		else
			SetLabel(BUTTON_CANCEL, "QM_Browser_Back");

		// The view switch on the first level; the label names the view it switches to
		SetButtonVisible(BUTTON_VIEW, m_iLevel == LEVEL_FIRST);
		if (s_bModFirst)
			SetLabel(BUTTON_VIEW, "QM_Browser_ViewFactionFirst");
		else
			SetLabel(BUTTON_VIEW, "QM_Browser_ViewModFirst");

		// All on/off and default need a faction and a mod: not on the first list
		SetButtonVisible(BUTTON_ALL, m_iLevel != LEVEL_FIRST);
		SetButtonVisible(BUTTON_SEARCH, m_iLevel >= LEVEL_GROUPS);
		SetLabel(BUTTON_SEARCH, "QM_Browser_Search");
		if (m_wSearch)
			m_wSearch.SetVisible(m_iLevel >= LEVEL_GROUPS);

		// Default on the item list only for an item with a browser rule: else there is nothing to reset
		bool canReset = m_iLevel != LEVEL_FIRST;
		if (m_iLevel == LEVEL_ITEMS)
		{
			string selectedState = StateOf(SelectedRow());
			canReset = HasOwnRule(SelectedRow());
		}

		SetButtonVisible(BUTTON_DEFAULT, canReset);
		// Held V: everything on this screen (all categories of the mod, or the items shown)
		SetButtonVisible(BUTTON_DEFAULT_ALL, m_iLevel >= LEVEL_GROUPS && !m_aRows.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected void SetButtonVisible(string tag, bool visible)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (button)
			button.SetVisible(visible, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static string FactionName(string key)
	{
		return QM_Text.FactionLabel(key);
	}

	//------------------------------------------------------------------------------------------------
	protected static string TargetName(string target)
	{
		if (target == QM_ArsenalBrowser.EVERYONE)
			return QM_Text.Get("QM_Browser_Everyone");

		return target;
	}

	//================================================================================================
	// Input
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Name in the game language or file name, both in lower case, contain the search text
	protected bool MatchesSearch(ResourceName prefab)
	{
		if (m_sSearch.IsEmpty())
			return true;

		if (QM_ArsenalFilter.NameOf(prefab).Contains(m_sSearch))
			return true;

		string file = FilePath.StripPath(prefab);
		file.ToLower();
		return file.Contains(m_sSearch);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_EditBoxComponent.m_OnTextChange (SCR_EditBoxComponent.c UpdateInteractionState, polled every 50 ms): on
	//! the category list a text opens the matching items of the whole mod, an empty text in that view goes back
	protected void OnSearchText(string text)
	{
		text.TrimInPlace();
		text.ToLower();
		if (text == m_sSearch)
			return;

		m_sSearch = text;
		if (!m_sSearch.IsEmpty() && m_iLevel == LEVEL_GROUPS)
		{
			m_sGroup = string.Empty;
			m_iLevel = LEVEL_ITEMS;
		}
		else if (m_sSearch.IsEmpty() && m_iLevel == LEVEL_ITEMS && m_sGroup.IsEmpty())
		{
			m_iLevel = LEVEL_GROUPS;
		}

		m_aSelected[LEVEL_ITEMS] = 0;
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSearchWriteEnter()
	{
		m_bWriting = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Write mode ends with Enter or Esc; the keys of that frame still belong to the box (the end is polled), so the
	//! list takes keys again one frame later
	protected void OnSearchWriteLeave(string text)
	{
		GetGame().GetCallqueue().CallLater(EndWriting, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void EndWriting()
	{
		m_bWriting = m_Search && m_Search.IsInWriteMode();
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearSearch()
	{
		m_sSearch = string.Empty;
		if (m_Search)
			m_Search.SetValue(string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	protected void Move(int step)
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;

		if (m_aRows.IsEmpty())
			return;

		int selected = m_aSelected[m_iLevel] + step;
		if (Math.AbsInt(step) == 1)
			selected = (selected + m_aRows.Count()) % m_aRows.Count();
		else
			selected = Math.ClampInt(selected, 0, m_aRows.Count() - 1);

		m_aSelected[m_iLevel] = selected;
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnUp()
	{
		Move(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDown()
	{
		Move(1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPageUp()
	{
		Move(-ROWS);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPageDown()
	{
		Move(ROWS);
	}

	//------------------------------------------------------------------------------------------------
	protected string SelectedRow()
	{
		int selected = m_aSelected[m_iLevel];
		if (!m_aRows.IsIndexValid(selected))
			return string.Empty;

		return m_aRows[selected];
	}

	//------------------------------------------------------------------------------------------------
	//! A (DialogConfirm): open the mod, faction or category, switch the item. The dialog stays open.
	override protected void OnConfirm()
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;

		if (!m_aRows.IsIndexValid(m_aSelected[m_iLevel]))
			return;

		string row = SelectedRow();
		if (m_iLevel == LEVEL_FIRST)
		{
			if (row.IsEmpty())
				return;

			if (s_bModFirst)
			{
				m_sMod = row;
				SelectOwnFaction(LEVEL_SECOND);
			}
			else
				m_sFaction = row;

			m_iLevel = LEVEL_SECOND;
			RequestOpen();
			Refresh();
			return;
		}

		if (m_iLevel == LEVEL_SECOND)
		{
			if (row.IsEmpty())
				return;

			if (s_bModFirst)
				m_sFaction = row;
			else
				m_sMod = row;

			m_iLevel = LEVEL_GROUPS;
			m_aSelected[LEVEL_GROUPS] = 0;
			if (!HasOpenStates())
			{
				m_mStates.Clear();
				m_mWhy.Clear();
				m_bWaiting = true;
				Request(QM_ArsenalBrowser.ACTION_STATES, m_sFaction, m_sMod);
			}

			Refresh();
			return;
		}

		if (m_iLevel == LEVEL_GROUPS)
		{
			m_sGroup = row;
			m_iLevel = LEVEL_ITEMS;
			m_aSelected[LEVEL_ITEMS] = 0;
			Refresh();
			return;
		}

		string state = StateOf(row);
		if (state.IsEmpty() || m_bWaiting)
			return;

		string wanted = QM_ArsenalBrowser.SET_ON;
		if (IsOn(state) || state == QM_ArsenalBrowser.STATE_BLOCKED)
			wanted = QM_ArsenalBrowser.SET_OFF;

		array<ResourceName> single = {};
		single.Insert(row);
		SendSet(wanted, single, m_sFaction);
	}

	//------------------------------------------------------------------------------------------------
	//! B (MenuBack): one level back, closes on the faction list
	override protected void OnCancel()
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;

		if (m_iLevel == LEVEL_FIRST)
		{
			// Staged switches: closing shows the review page first (design: Arsenal rights, review page)
			if (m_iStaged > 0)
			{
				Close();
				GetGame().GetCallqueue().CallLater(QM_ArsenalReviewDialog.Open, 300);
				return;
			}

			super.OnCancel();
			return;
		}

		// A search ends first; the search over the whole mod goes back to the category list
		if (!m_sSearch.IsEmpty())
		{
			bool wholeMod = m_iLevel == LEVEL_ITEMS && m_sGroup.IsEmpty();
			ClearSearch();
			if (wholeMod)
				m_iLevel = LEVEL_GROUPS;

			Refresh();
			return;
		}

		m_iLevel--;
		// The search belongs to the mod and faction
		if (m_iLevel < LEVEL_GROUPS)
			ClearSearch();

		// View Mod > Faction: a switch further in answered with the counts per mod; ask for the counts per faction
		// of the open mod again (review 19 December 2026)
		if (m_iLevel == LEVEL_SECOND && s_bModFirst)
			RequestOpen();

		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		if (m_bWriting)
			return;

		super.OnButtonPressed(button);
		string tag = GetButtonTag(button);
		m_sNotice = string.Empty;
		if (tag == BUTTON_VIEW)
		{
			if (m_iLevel != LEVEL_FIRST)
				return;

			s_bModFirst = !s_bModFirst;
			if (s_bModFirst)
				m_aSelected[LEVEL_FIRST] = 0;
			else
				SelectOwnFaction(LEVEL_FIRST);

			m_aSelected[LEVEL_SECOND] = 0;
			Refresh();
			return;
		}

		if (tag == BUTTON_SEARCH)
		{
			if (m_Search && m_iLevel >= LEVEL_GROUPS)
				m_Search.ActivateWriteMode(true);

			return;
		}

		if (tag == BUTTON_TARGET)
		{
			if (m_aTargets.Count() < 2)
				return;

			m_iTarget = (m_iTarget + 1) % m_aTargets.Count();
			RequestOpen();
			Refresh();
			return;
		}

		if (tag == BUTTON_DEFAULT_ALL)
		{
			// Everything on this screen: on the category list the whole mod, on the item list the items shown (the
			// category or the search results)
			if (m_bWaiting || m_iLevel < LEVEL_GROUPS || m_aRows.IsEmpty())
				return;

			array<ResourceName> shown = {};
			if (m_iLevel == LEVEL_GROUPS)
			{
				ItemsOf(m_sMod, string.Empty, shown);
			}
			else
			{
				foreach (string shownRow : m_aRows)
					shown.Insert(shownRow);
			}

			// Only the items with a rule of their own: else the list would look the same and say nothing
			array<ResourceName> ownRule = {};
			foreach (ResourceName shownPrefab : shown)
			{
				if (HasOwnRule(shownPrefab))
					ownRule.Insert(shownPrefab);
			}

			if (ownRule.IsEmpty())
			{
				m_sNotice = QM_Text.Get("QM_Browser_ResetNothing");
				Refresh();
				return;
			}

			m_sNotice = QM_Text.Get("QM_Browser_ResetDone", ownRule.Count().ToString());
			SendSet(QM_ArsenalBrowser.SET_DEFAULT, ownRule, m_sFaction);
			return;

		}

		if (tag != BUTTON_ALL && tag != BUTTON_DEFAULT)
			return;

		if (m_bWaiting || m_iLevel == LEVEL_FIRST)
			return;

		// Scope: the selected mod in the open faction (or the selected faction for the open mod), the selected
		// category, or on the item list the item (default) or the category (all)
		array<ResourceName> prefabs = {};
		string factionKey = m_sFaction;
		if (m_iLevel == LEVEL_SECOND && s_bModFirst)
		{
			string selectedFaction = SelectedRow();
			if (selectedFaction.IsEmpty() || m_sSummaryMod != m_sMod)
				return;

			// SendSet names the open mod; the faction is the selected one
			m_sFaction = selectedFaction;
			factionKey = selectedFaction;
			ItemsOf(m_sMod, string.Empty, prefabs);
		}
		else if (m_iLevel == LEVEL_SECOND)
		{
			string selectedMod = SelectedRow();
			if (selectedMod.IsEmpty() || m_sSummaryFaction != m_sFaction)
				return;

			// SendSet names the open mod
			m_sMod = selectedMod;
			ItemsOf(m_sMod, string.Empty, prefabs);
		}
		else if (m_iLevel == LEVEL_GROUPS)
		{
			ItemsOf(m_sMod, SelectedRow(), prefabs);
		}
		else if (tag == BUTTON_DEFAULT)
		{
			string item = SelectedRow();
			if (!item.IsEmpty())
				prefabs.Insert(item);
		}
		else
		{
			// The list as shown: the category, filtered by the search
			foreach (string row : m_aRows)
				prefabs.Insert(row);
		}

		if (prefabs.IsEmpty())
			return;

		if (tag == BUTTON_DEFAULT)
		{
			SendSet(QM_ArsenalBrowser.SET_DEFAULT, prefabs, factionKey);
			return;
		}

		// All on, unless all are on already or all carry an on rule (some of them may be blocked by a stronger rule)
		int on;
		int switchedOn;
		int total = prefabs.Count();
		if (m_iLevel == LEVEL_SECOND && s_bModFirst)
		{
			on = m_mFactionOn.Get(factionKey);
			total = m_mFactionTotal.Get(factionKey);
			switchedOn = m_mFactionSwitchedOn.Get(factionKey);
		}
		else if (m_iLevel == LEVEL_SECOND)
		{
			on = m_mModOn.Get(m_sMod);
			total = m_mModCountTotal.Get(m_sMod);
			switchedOn = m_mModSwitchedOn.Get(m_sMod);
		}
		else
		{
			int known;
			CountOn(prefabs, on, known, switchedOn);
		}

		string wanted = QM_ArsenalBrowser.SET_ON;
		if (on >= total || switchedOn >= total)
			wanted = QM_ArsenalBrowser.SET_OFF;

		SendSet(wanted, prefabs, factionKey);
	}
}

//! The review page of the arsenal browser (design: Arsenal rights, review page; 18 December 2026): what the staged
//! switches change per target (Everyone, each role profile), by mod, and which items join a faction's crate.
//! "Apply" saves arsenal.json and sends the rules once, "Discard" drops the switches, "Back" returns to the browser.
class QM_ArsenalReviewDialog : SCR_ConfigurableDialogUi
{
	protected static const string BUTTON_DISCARD = "qm_discard";

	//------------------------------------------------------------------------------------------------
	static void Open()
	{
		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
		preset.m_sTag = "QM_ArsenalReview";
		preset.m_sTitle = QM_Text.Get("QM_Review_Title");
		preset.m_sMessage = QM_Text.Get("QM_Repair_Loading");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_DISCARD, "MenuDelete", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));
		CreateByPreset(preset, new QM_ArsenalReviewDialog());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		array<string> labels = {QM_Text.Get("QM_Browser_Back"), QM_Text.Get("QM_Review_Discard"), QM_Text.Get("QM_Review_Apply")};
		QM_ConfigDialog.FitToButtons(GetRootWidget(), labels, 1100);
		FindButton(BUTTON_CANCEL).SetLabel(labels[0]);
		FindButton(BUTTON_DISCARD).SetLabel(labels[1]);
		FindButton(BUTTON_CONFIRM).SetLabel(labels[2]);
		// Asked a frame later: the dialog becomes the current one after OnMenuOpen (SCR_ConfigurableDialogUI.c:200-202)
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			GetGame().GetCallqueue().CallLater(controller.QM_RequestArsenal, 0, false, QM_ArsenalBrowser.ACTION_REVIEW, string.Empty, QM_ArsenalBrowser.EVERYONE, string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the server's review (QM_ArsenalBrowser.Diff)
	static void OnReview(string payload)
	{
		QM_ArsenalReviewDialog dialog = QM_ArsenalReviewDialog.Cast(GetCurrentDialog());
		if (!dialog)
			return;

		array<string> lines = {};
		payload.Split("\n", lines, true);
		string text;
		foreach (string line : lines)
		{
			array<string> parts = {};
			line.Split("|", parts, false);
			if (line.StartsWith("+") && parts.Count() >= 2)
			{
				text += QM_Text.Get("QM_Review_Crate", QM_Text.FactionLabel(QM_Str.Tail(parts[0], 1)), parts[1]) + "\n";
				continue;
			}

			if (parts.Count() < 5)
				continue;

			string target = parts[0];
			if (target == QM_ArsenalBrowser.EVERYONE)
				target = QM_Text.Get("QM_Browser_Everyone");

			text += target + ": " + QM_Text.Get("QM_Review_Counts", parts[1], parts[2]) + ", " + QM_Text.Get("QM_Review_Reset", parts[3]);
			if (!parts[4].IsEmpty())
			{
				string mods = parts[4];
				mods.Replace(",", ", ");
				mods.Replace(":", " ");
				text += "  (" + mods + ")";
			}

			text += "\n";
		}

		if (text.IsEmpty())
		{
			dialog.SetMessage(QM_Text.Get("QM_Review_Nothing"));
			dialog.FindButton(BUTTON_CONFIRM).SetVisible(false, false);
			dialog.FindButton(BUTTON_DISCARD).SetVisible(false, false);
			return;
		}

		dialog.SetMessage(text + "\n" + QM_Text.Get("QM_Review_Hint"));
	}

	//------------------------------------------------------------------------------------------------
	protected void Send(int action)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestArsenal(action, string.Empty, QM_ArsenalBrowser.EVERYONE, string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnConfirm()
	{
		Send(QM_ArsenalBrowser.ACTION_CONFIRM);
		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	//! Back: to the browser, the switches stay staged
	override protected void OnCancel()
	{
		super.OnCancel();
		GetGame().GetCallqueue().CallLater(QM_ArsenalBrowserDialog.Open, 300);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		super.OnButtonPressed(button);
		if (m_sLastPressedButtonTag != BUTTON_DISCARD)
			return;

		Send(QM_ArsenalBrowser.ACTION_DISCARD);
		Close();
	}
}

