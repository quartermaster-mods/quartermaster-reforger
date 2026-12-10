//! The role manager on the Game Master's machine (design: Role manager in the Game Master, 1.9.1). A vanilla
//! configurable dialog built in script like the arsenal browser, no own layout. Two levels: the roles of roles.json in
//! file order, and the fields of one role. The server (QM_RoleManager) changes roles.json and answers with the list.
//!
//! Controls (vanilla menu actions, chimeraInputCommon.conf): up/down select (MenuUp :1446, MenuDown :1472), A
//! (DialogConfirm :3152) edits the role, the name or opens the item selection, left/right (MenuLeft :1356, MenuRight
//! :1393) change a field, Y (MenuFavourite :3109) a new role as a copy, X (MenuRefresh :2570) on/off, LB/RB
//! (MenuTabLeft :1770, MenuTabRight :1829) move the role up/down or, for a role of every faction, choose the faction
//! whose soldier is edited, R3/V held (MenuUnsubscribeAll :4336, InputFilterHoldOnce) deletes, B (MenuBack) back or close.
class QM_RoleManagerDialog : SCR_ConfigurableDialogUi
{
	protected static QM_RoleManagerDialog s_Current;

	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName TEXT_LAYOUT = "{3FF33FC224E0C76C}UI/layouts/WidgetLibrary/RichTextWidgets/RichText_BodySmall.layout";
	protected static const ResourceName EDIT_LAYOUT = "{0022F0B45ADBC5AC}UI/layouts/WidgetLibrary/EditBox/WLib_EditBox.layout";
	protected static const ResourceName SEARCH_LAYOUT = "{67B4F07635959DC7}UI/layouts/WidgetLibrary/EditBox/WLib_EditBoxSearch.layout";
	//! The soldier on the right while a role is open: the vanilla loadout preview of the role selection, as in the
	//! locker menu (QM_LockerDialog FIGURE_LAYOUT, PREVIEW_MANAGER)
	protected static const ResourceName FIGURE_LAYOUT = "{55E4F7C989878CF8}UI/layouts/Menus/RoleSelection/LoadoutPreview.layout";
	protected static const ResourceName PREVIEW_MANAGER = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";
	protected static const float FIGURE_WIDTH = 300;
	protected static const float FIGURE_HEIGHT = 440;

	protected static const float WIDTH = 1100;
	protected static const int ROWS = 16;

	protected static const int LEVEL_LIST = 0;
	protected static const int LEVEL_EDIT = 1;

	protected static const int FIELD_NAME = 0;
	protected static const int FIELD_FACTION = 1;
	protected static const int FIELD_ICON = 2;
	protected static const int FIELD_LIMIT = 3;
	protected static const int FIELD_SOLDIER = 4;
	protected static const int FIELD_GM_ONLY = 5;
	protected static const int FIELD_ACTIVE = 6;
	protected static const int FIELD_ARSENAL = 7;
	protected static const int FIELD_COUNT = 8;

	protected static const string BUTTON_NEW = "qm_new";
	protected static const string BUTTON_TOGGLE = "qm_toggle";
	protected static const string BUTTON_DELETE = "qm_delete";
	protected static const string BUTTON_UP = "qm_up";
	protected static const string BUTTON_DOWN = "qm_down";

	//! One line of the server's list per role, split at |
	protected ref array<ref array<string>> m_aRoles = {};
	protected bool m_bOwnSource = true;
	protected int m_iLevel;
	protected int m_iSelected;
	protected int m_iField;
	//! The role whose fields are open, by ID: the list may change under it
	protected string m_sEditId;
	//! Select the role after this index once the list arrives (new role)
	protected int m_iSelectAfter = -1;
	protected bool m_bWaiting;
	protected string m_sNotice;
	//! Delete needs a second hold on the same role (Ben, 10 December 2026: one hold deleted a role by accident)
	protected string m_sDeleteArmed;

	//! Faction keys of the mission, playable ones first; for a role of every faction the soldier is set per faction
	protected ref array<string> m_aFactions = {};
	protected int m_iSoldierFaction;

	protected TextWidget m_wHint;
	protected TextWidget m_wPath;
	protected ref array<TextWidget> m_aRowWidgets = {};
	protected Widget m_wFigureBox;
	protected ItemPreviewWidget m_wFigure;
	protected ResourceName m_sFigurePrefab;
	protected ref QM_FigureTurn m_FigureTurn = new QM_FigureTurn();
	protected Widget m_wName;
	protected SCR_EditBoxComponent m_NameBox;
	protected bool m_bWriting;

	//------------------------------------------------------------------------------------------------
	//! Opens the role manager (client, from QM_ConfigDialog)
	static void Open()
	{
		if (s_Current)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_RoleManager";
		preset.m_sTitle = QM_Text.Get("QM_Roles_Title");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_NEW, "MenuFavourite", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_DELETE, "MenuUnsubscribeAll", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_UP, "MenuTabLeft", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_DOWN, "MenuTabRight", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_TOGGLE, "MenuRefresh", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_RoleManagerDialog dialog = new QM_RoleManagerDialog();
		s_Current = dialog;
		if (!CreateByPreset(preset, dialog))
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Answer of the server (QM_PlayerController.QM_RpcDo_Roles)
	static void OnAnswer(int action, string payload)
	{
		if (s_Current)
			s_Current.Receive(payload);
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

		array<string> keys = {"QM_LockerMenu_Close", "QM_Roles_New", "QM_Roles_Delete", "QM_Roles_MoveUp", "QM_Roles_MoveDown", "QM_Roles_Toggle", "QM_Roles_Edit"};
		array<string> labels = {};
		foreach (string key : keys)
			labels.Insert(QM_Text.Get(key));

		QM_ConfigDialog.FitToButtons(root, labels, WIDTH);

		ReadFactions();
		BuildContent(root.FindAnyWidget("ContentLayoutContainer"));

		InputManager input = GetGame().GetInputManager();
		input.AddActionListener("MenuUp", EActionTrigger.DOWN, OnUp);
		input.AddActionListener("MenuDown", EActionTrigger.DOWN, OnDown);
		input.AddActionListener("MenuLeft", EActionTrigger.DOWN, OnLeft);
		input.AddActionListener("MenuRight", EActionTrigger.DOWN, OnRight);

		m_bWaiting = true;
		Request(QM_RoleManager.ACTION_LIST, string.Empty);
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);
		if (m_wFigureBox && m_wFigureBox.IsVisible())
			m_FigureTurn.Update(tDelta);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		m_FigureTurn.Reset();
		GetGame().GetCallqueue().Remove(EndWriting);
		InputManager input = GetGame().GetInputManager();
		input.RemoveActionListener("MenuUp", EActionTrigger.DOWN, OnUp);
		input.RemoveActionListener("MenuDown", EActionTrigger.DOWN, OnDown);
		input.RemoveActionListener("MenuLeft", EActionTrigger.DOWN, OnLeft);
		input.RemoveActionListener("MenuRight", EActionTrigger.DOWN, OnRight);

		super.OnMenuClose();
		if (s_Current == this)
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every faction of the mission, playable ones first (SCR_Faction.IsPlayable, SCR_Faction.c:342)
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

		SCR_Faction own = QM_RuleEngine.FactionOf(SCR_PlayerController.GetLocalControlledEntity());
		if (own)
			m_iSoldierFaction = Math.Max(m_aFactions.Find(own.GetFactionKey()), 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildContent(Widget container)
	{
		if (!container)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		Widget page = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, container);
		AlignableSlot.SetHorizontalAlign(page, LayoutHorizontalAlign.Stretch);

		m_wHint = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, page));
		if (m_wHint)
		{
			AlignableSlot.SetHorizontalAlign(m_wHint, LayoutHorizontalAlign.Center);
			m_wHint.SetOpacity(0.7);
			LayoutSlot.SetPadding(m_wHint, 0, 0, 0, 8);
		}

		// The name box: the vanilla edit box, the search box if that layout has no edit box component
		m_wName = workspace.CreateWidgets(EDIT_LAYOUT, page);
		if (m_wName)
			m_NameBox = SCR_EditBoxComponent.Cast(m_wName.FindHandler(SCR_EditBoxComponent));

		if (!m_NameBox)
		{
			if (m_wName)
				m_wName.RemoveFromHierarchy();

			m_wName = workspace.CreateWidgets(SEARCH_LAYOUT, page);
			if (m_wName)
				m_NameBox = SCR_EditBoxComponent.Cast(m_wName.FindHandler(SCR_EditBoxComponent));
		}

		if (m_wName)
		{
			LayoutSlot.SetPadding(m_wName, 0, 0, 0, 6);
			m_wName.SetVisible(false);
		}

		if (m_NameBox)
		{
			m_NameBox.m_OnWriteModeEnter.Insert(OnNameWriteEnter);
			m_NameBox.m_OnWriteModeLeave.Insert(OnNameWriteLeave);
		}

		m_wPath = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, page));
		if (m_wPath)
			LayoutSlot.SetPadding(m_wPath, 0, 0, 0, 6);

		// Body: the rows left, the soldier right (only while a role is open)
		Color white = Color.FromInt(Color.WHITE);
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

		SizeLayoutWidget figureSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, body));
		if (!figureSize)
			return;

		m_wFigureBox = figureSize;
		figureSize.EnableWidthOverride(true);
		figureSize.SetWidthOverride(FIGURE_WIDTH);
		figureSize.EnableHeightOverride(true);
		figureSize.SetHeightOverride(FIGURE_HEIGHT);
		Widget figureRoot = workspace.CreateWidgets(FIGURE_LAYOUT, figureSize);
		if (figureRoot)
		{
			AlignableSlot.SetHorizontalAlign(figureRoot, LayoutHorizontalAlign.Stretch);
			AlignableSlot.SetVerticalAlign(figureRoot, LayoutVerticalAlign.Stretch);
			m_wFigure = ItemPreviewWidget.Cast(figureRoot.FindAnyWidget("Preview"));
			// The vanilla layout draws it at 0.393
			if (m_wFigure)
			{
				m_wFigure.SetOpacity(1);
				m_FigureTurn.Attach(m_wFigure);
			}
		}

		figureSize.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	//! The soldier the role spawns as: its own choice, else the prefab the deploy menu previews for its slot
	//! (QM_RoleSlotLoadout.QM_GetPreviewPrefab, else the slot's spawn prefab)
	protected ResourceName FigureOf(notnull array<string> role)
	{
		ResourceName prefab = SoldierOf(role);
		if (!prefab.IsEmpty())
			return prefab;

		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return ResourceName.Empty;

		QM_RoleSlotLoadout slot = loadoutManager.QM_FindRoleSlot(SoldierFaction(role), role[0]);
		if (!slot)
			return ResourceName.Empty;

		prefab = QM_RoleSlotLoadout.QM_GetPreviewPrefab(slot);
		if (prefab.IsEmpty())
			prefab = slot.GetLoadoutResource();

		return prefab;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the soldier while a role is open; renders only when the prefab changed
	protected void UpdateFigure(array<string> role)
	{
		if (!m_wFigureBox || !m_wFigure)
			return;

		ResourceName prefab;
		if (m_iLevel == LEVEL_EDIT && role)
			prefab = FigureOf(role);

		m_wFigureBox.SetVisible(!prefab.IsEmpty());
		if (prefab == m_sFigurePrefab)
			return;

		m_sFigurePrefab = prefab;
		if (prefab.IsEmpty())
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

		m_FigureTurn.Reset();
		IEntity figure = manager.ResolvePreviewEntityForPrefab(prefab);
		if (figure)
			manager.SetPreviewItem(m_wFigure, figure, m_FigureTurn.SetEntity(figure), true);
		else
			manager.SetPreviewItemFromPrefab(m_wFigure, prefab, null, true);
	}

	//================================================================================================
	// Server
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void Request(int action, string arg)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestRoles(action, arg);
	}

	//------------------------------------------------------------------------------------------------
	protected void Send(int action, string arg)
	{
		if (m_bWaiting)
			return;

		m_bWaiting = true;
		m_sNotice = string.Empty;
		Request(action, arg);
		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	protected void SendField(string field, string value)
	{
		array<string> role = SelectedRole();
		if (role)
			Send(QM_RoleManager.ACTION_SET, string.Format("%1\n%2\n%3", role[0], field, value));
	}

	//------------------------------------------------------------------------------------------------
	//! See QM_RoleManager for the format
	protected void Receive(string payload)
	{
		array<string> lines = {};
		payload.Split("\n", lines, false);
		if (lines.Count() < 2)
			return;

		string notice = lines[0];
		if (notice.StartsWith("#"))
		{
			array<string> parts = {};
			notice.Substring(1, notice.Length() - 1).Split("|", parts, false);
			parts.Resize(3);
			m_sNotice = QM_Text.Get(parts[0], parts[1], parts[2]);
		}

		m_bOwnSource = lines[1] == "1";
		m_aRoles.Clear();
		for (int i = 2; i < lines.Count(); i++)
		{
			array<string> fields = {};
			lines[i].Split("|", fields, false);
			if (fields.Count() < 11)
				continue;

			m_aRoles.Insert(fields);
		}

		// Keep the open role by ID; a new role sits right after its source
		if (m_iSelectAfter >= 0)
		{
			m_iSelected = m_iSelectAfter + 1;
			m_iSelectAfter = -1;
		}
		else if (!m_sEditId.IsEmpty())
		{
			foreach (int index, array<string> role : m_aRoles)
			{
				if (role[0] == m_sEditId)
					m_iSelected = index;
			}
		}

		m_iSelected = Math.ClampInt(m_iSelected, 0, Math.Max(m_aRoles.Count() - 1, 0));
		if (m_iLevel == LEVEL_EDIT && !SelectedRole())
			m_iLevel = LEVEL_LIST;

		m_bWaiting = false;
		Refresh();
	}

	//================================================================================================
	// List
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected array<string> SelectedRole()
	{
		if (!m_aRoles.IsIndexValid(m_iSelected))
			return null;

		return m_aRoles[m_iSelected];
	}

	//------------------------------------------------------------------------------------------------
	protected static string Translated(string text)
	{
		if (text.StartsWith("#"))
			return WidgetManager.Translate(text);

		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected static string FactionName(string key)
	{
		if (key == QM_RoleStore.ANY_FACTION)
			return QM_Text.Get("QM_Roles_AllFactions");

		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return key;

		Faction faction = factionManager.GetFactionByKey(key);
		if (!faction)
			return key;

		return faction.GetFactionName();
	}

	//------------------------------------------------------------------------------------------------
	//! "ROLE_MACHINEGUNNER" -> "Machinegunner"
	protected static string IconName(string label)
	{
		if (label.IsEmpty())
			return QM_Text.Get("QM_Roles_Automatic");

		string text = label;
		if (text.StartsWith("ROLE_"))
			text = text.Substring(5, text.Length() - 5);

		text.ToLower();
		if (text.IsEmpty())
			return label;

		string first = text.Substring(0, 1);
		first.ToUpper();
		return first + text.Substring(1, text.Length() - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected static string YesNo(string bit)
	{
		if (bit == "1")
			return QM_Text.Get("QM_Roles_Yes");

		return QM_Text.Get("QM_Roles_No");
	}

	//------------------------------------------------------------------------------------------------
	protected string ListRowText(notnull array<string> role)
	{
		string state = "[x]";
		if (role[4] != "1")
			state = "[  ]";

		string text = string.Format("%1  %2   %3", state, Translated(role[1]), FactionName(role[2]));
		if (role[3].ToInt() > 0)
			text += "   " + QM_Text.Get("QM_Roles_LimitTag", role[3]);

		if (role[5] == "1")
			text += "   " + QM_Text.Get("QM_Roles_GmTag");

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! The faction whose soldier the soldier field shows: the role's own, or for a role of every faction the one chosen
	//! with LB/RB
	protected string SoldierFaction(notnull array<string> role)
	{
		if (role[2] != QM_RoleStore.ANY_FACTION)
			return role[2];

		if (!m_aFactions.IsIndexValid(m_iSoldierFaction))
			return string.Empty;

		return m_aFactions[m_iSoldierFaction];
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName SoldierOf(notnull array<string> role)
	{
		if (role[2] != QM_RoleStore.ANY_FACTION)
			return role[7];

		string factionKey = SoldierFaction(role);
		array<string> pairs = {};
		role[9].Split(";", pairs, true);
		foreach (string pair : pairs)
		{
			int split = pair.IndexOf("=");
			if (split > 0 && pair.Substring(0, split) == factionKey)
				return pair.Substring(split + 1, pair.Length() - split - 1);
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected string FieldText(notnull array<string> role, int field)
	{
		switch (field)
		{
			case FIELD_NAME: return QM_Text.Get("QM_Roles_FieldName", Translated(role[1]));
			case FIELD_FACTION: return QM_Text.Get("QM_Roles_FieldFaction", FactionName(role[2]));
			case FIELD_ICON: return QM_Text.Get("QM_Roles_FieldIcon", IconName(role[6]));
			case FIELD_LIMIT:
			{
				string limit = role[3];
				if (limit.ToInt() <= 0)
					limit = QM_Text.Get("QM_Roles_NoLimit");

				return QM_Text.Get("QM_Roles_FieldLimit", limit);
			}

			case FIELD_SOLDIER:
			{
				string soldier = QM_Text.Get("QM_Roles_Automatic");
				ResourceName prefab = SoldierOf(role);
				if (!prefab.IsEmpty())
					soldier = FilePath.StripExtension(FilePath.StripPath(prefab));

				return QM_Text.Get("QM_Roles_FieldSoldier", FactionName(SoldierFaction(role)), soldier);
			}

			case FIELD_GM_ONLY: return QM_Text.Get("QM_Roles_FieldGmOnly", YesNo(role[5]));
			case FIELD_ACTIVE: return QM_Text.Get("QM_Roles_FieldActive", YesNo(role[4]));
			case FIELD_ARSENAL:
			{
				if (role[10] == "1")
					return QM_Text.Get("QM_Roles_FieldArsenal");

				return QM_Text.Get("QM_Roles_NoProfile");
			}
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void Refresh()
	{
		if (m_wHint)
		{
			if (!m_bOwnSource)
				m_wHint.SetText(QM_Text.Get("QM_Roles_OtherSource"));
			else if (m_iLevel == LEVEL_EDIT)
				m_wHint.SetText(QM_Text.Get("QM_Roles_EditHint"));
			else
				m_wHint.SetText(QM_Text.Get("QM_Roles_ListHint"));
		}

		array<string> role = SelectedRole();
		if (m_wPath)
		{
			string path = QM_Text.Get("QM_Roles_Title");
			if (m_iLevel == LEVEL_EDIT && role)
				path += "  >  " + Translated(role[1]);

			if (m_iLevel == LEVEL_LIST && !m_aRoles.IsEmpty())
				path += string.Format("   (%1/%2)", m_iSelected + 1, m_aRoles.Count());

			if (m_bWaiting)
				path += "   …";

			if (!m_sNotice.IsEmpty())
				path += "   –   " + m_sNotice;

			m_wPath.SetText(path);
		}

		array<string> rows = {};
		int selected = m_iSelected;
		if (m_iLevel == LEVEL_EDIT && role)
		{
			for (int field = 0; field < FIELD_COUNT; field++)
				rows.Insert(FieldText(role, field));

			selected = m_iField;
		}
		else
		{
			foreach (array<string> listed : m_aRoles)
				rows.Insert(ListRowText(listed));
		}

		int top = Math.Max(0, Math.Min(selected - ROWS / 2, rows.Count() - ROWS));
		Color normal = Color.FromInt(Color.WHITE);
		Color highlight = Color.FromInt(UIColors.CONTRAST_COLOR.PackToInt());
		foreach (int i, TextWidget widget : m_aRowWidgets)
		{
			int index = top + i;
			if (index >= rows.Count())
			{
				widget.SetText(string.Empty);
				if (i == 0 && rows.IsEmpty())
					widget.SetText(QM_Text.Get("QM_LockerMenu_Loading"));

				continue;
			}

			if (index == selected)
			{
				widget.SetText("> " + rows[index]);
				widget.SetColor(highlight);
			}
			else
			{
				widget.SetText("   " + rows[index]);
				widget.SetColor(normal);
			}
		}

		UpdateFigure(role);

		// Footer
		bool list = m_iLevel == LEVEL_LIST;
		SetButtonVisible(BUTTON_NEW, list && role != null);
		SetButtonVisible(BUTTON_DELETE, list && m_aRoles.Count() > 1);
		SetButtonVisible(BUTTON_TOGGLE, list && role != null);
		SetLabel(BUTTON_NEW, "QM_Roles_New");
		SetLabel(BUTTON_DELETE, "QM_Roles_Delete");
		SetLabel(BUTTON_TOGGLE, "QM_Roles_Toggle");

		bool everyFaction = role && role[2] == QM_RoleStore.ANY_FACTION;
		bool soldierField = !list && m_iField == FIELD_SOLDIER && everyFaction && m_aFactions.Count() > 1;
		SetButtonVisible(BUTTON_UP, (list && role != null) || soldierField);
		SetButtonVisible(BUTTON_DOWN, (list && role != null) || soldierField);
		if (list)
		{
			SetLabel(BUTTON_UP, "QM_Roles_MoveUp");
			SetLabel(BUTTON_DOWN, "QM_Roles_MoveDown");
			SetLabel(BUTTON_CONFIRM, "QM_Roles_Edit");
			SetLabel(BUTTON_CANCEL, "QM_LockerMenu_Close");
		}
		else
		{
			SetLabel(BUTTON_UP, "QM_Roles_PrevFaction");
			SetLabel(BUTTON_DOWN, "QM_Roles_NextFaction");
			SetLabel(BUTTON_CANCEL, "QM_Browser_Back");
			if (m_iField == FIELD_NAME)
				SetLabel(BUTTON_CONFIRM, "QM_Roles_Rename");
			else if (m_iField == FIELD_ARSENAL)
				SetLabel(BUTTON_CONFIRM, "QM_Browser_Open");
			else
				SetLabel(BUTTON_CONFIRM, "QM_Roles_Change");
		}

		SetButtonVisible(BUTTON_CONFIRM, role && (list || m_iField != FIELD_ARSENAL || role[10] == "1"));
	}

	//------------------------------------------------------------------------------------------------
	protected void SetLabel(string tag, string key)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (button)
			button.SetLabel(QM_Text.Get(key));
	}

	//------------------------------------------------------------------------------------------------
	protected void SetButtonVisible(string tag, bool visible)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (button)
			button.SetVisible(visible, false);
	}

	//================================================================================================
	// Input
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void Select(int step)
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;
		m_sDeleteArmed = string.Empty;
		if (m_iLevel == LEVEL_EDIT)
		{
			m_iField = (m_iField + step + FIELD_COUNT) % FIELD_COUNT;
		}
		else if (!m_aRoles.IsEmpty())
		{
			m_iSelected = (m_iSelected + step + m_aRoles.Count()) % m_aRoles.Count();
		}

		Refresh();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnUp()
	{
		Select(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDown()
	{
		Select(1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLeft()
	{
		Change(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRight()
	{
		Change(1);
	}

	//------------------------------------------------------------------------------------------------
	//! Left/right on a field: the previous or next value
	protected void Change(int step)
	{
		if (m_bWriting || m_iLevel != LEVEL_EDIT || m_bWaiting)
			return;

		array<string> role = SelectedRole();
		if (!role)
			return;

		switch (m_iField)
		{
			case FIELD_FACTION:
			{
				array<string> keys = {QM_RoleStore.ANY_FACTION};
				foreach (string key : m_aFactions)
					keys.Insert(key);

				SendField(QM_RoleManager.FIELD_FACTION, Cycle(keys, role[2], step));
				return;
			}

			case FIELD_ICON:
			{
				array<string> labels = {};
				QM_RoleManager.GetIconLabels(labels);
				SendField(QM_RoleManager.FIELD_ICON, Cycle(labels, role[6], step));
				return;
			}

			case FIELD_LIMIT:
			{
				int limit = Math.ClampInt(role[3].ToInt() + step, 0, QM_RoleManager.MAX_LIMIT);
				if (limit != role[3].ToInt())
					SendField(QM_RoleManager.FIELD_LIMIT, limit.ToString());

				return;
			}

			case FIELD_SOLDIER:
			{
				string factionKey = SoldierFaction(role);
				if (factionKey.IsEmpty())
					return;

				array<ResourceName> characters = {};
				QM_RoleManager.GetCharacters(factionKey, characters);
				array<string> values = {string.Empty};
				foreach (ResourceName character : characters)
					values.Insert(character);

				string value = Cycle(values, SoldierOf(role), step);
				if (role[2] == QM_RoleStore.ANY_FACTION)
					value = factionKey + "=" + value;

				SendField(QM_RoleManager.FIELD_SOLDIER, value);
				return;
			}

			case FIELD_GM_ONLY:
			{
				SendField(QM_RoleManager.FIELD_GM_ONLY, Flip(role[5]));
				return;
			}

			case FIELD_ACTIVE:
			{
				SendField(QM_RoleManager.FIELD_ACTIVE, Flip(role[4]));
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string Cycle(notnull array<string> values, string current, int step)
	{
		if (values.IsEmpty())
			return current;

		int index = values.Find(current);
		if (index < 0)
			return values[0];

		return values[(index + step + values.Count()) % values.Count()];
	}

	//------------------------------------------------------------------------------------------------
	protected static string Flip(string bit)
	{
		if (bit == "1")
			return "0";

		return "1";
	}

	//------------------------------------------------------------------------------------------------
	//! A (DialogConfirm): edit the role; on a field: rename, open the item selection, or the next value
	override protected void OnConfirm()
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;
		m_sDeleteArmed = string.Empty;
		array<string> role = SelectedRole();
		if (!role)
			return;

		if (m_iLevel == LEVEL_LIST)
		{
			m_iLevel = LEVEL_EDIT;
			m_iField = FIELD_NAME;
			m_sEditId = role[0];
			Refresh();
			return;
		}

		if (m_iField == FIELD_NAME)
		{
			if (!m_NameBox || m_bWaiting)
				return;

			m_wName.SetVisible(true);
			m_NameBox.SetValue(Translated(role[1]));
			m_NameBox.ActivateWriteMode(true);
			return;
		}

		if (m_iField == FIELD_ARSENAL)
		{
			if (role[10] != "1")
				return;

			// The item selection opens after this dialog is gone, one vanilla dialog at a time
			QM_ArsenalBrowserDialog.SetFirstTarget(role[8]);
			Close();
			GetGame().GetCallqueue().CallLater(QM_ArsenalBrowserDialog.Open, 300);
			return;
		}

		Change(1);
	}

	//------------------------------------------------------------------------------------------------
	//! B (MenuBack): back to the list, closes on the list
	override protected void OnCancel()
	{
		if (m_bWriting)
			return;

		m_sNotice = string.Empty;
		m_sDeleteArmed = string.Empty;
		if (m_iLevel == LEVEL_EDIT)
		{
			m_iLevel = LEVEL_LIST;
			m_sEditId = string.Empty;
			Refresh();
			return;
		}

		super.OnCancel();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		if (m_bWriting)
			return;

		super.OnButtonPressed(button);
		string tag = GetButtonTag(button);
		array<string> role = SelectedRole();
		if (!role)
			return;

		string armed = m_sDeleteArmed;
		m_sDeleteArmed = string.Empty;

		if (m_iLevel == LEVEL_EDIT)
		{
			// LB/RB: the faction whose soldier a role of every faction uses
			if ((tag == BUTTON_UP || tag == BUTTON_DOWN) && m_iField == FIELD_SOLDIER && !m_aFactions.IsEmpty())
			{
				int step = 1;
				if (tag == BUTTON_UP)
					step = -1;

				m_iSoldierFaction = (m_iSoldierFaction + step + m_aFactions.Count()) % m_aFactions.Count();
				Refresh();
			}

			return;
		}

		switch (tag)
		{
			case BUTTON_NEW:
			{
				m_iSelectAfter = m_iSelected;
				Send(QM_RoleManager.ACTION_NEW, string.Format("%1\n%2", role[0], QM_Text.Get("QM_Roles_CopyName", Translated(role[1]))));
				return;
			}

			case BUTTON_TOGGLE:
			{
				Send(QM_RoleManager.ACTION_SET, string.Format("%1\n%2\n%3", role[0], QM_RoleManager.FIELD_ACTIVE, Flip(role[4])));
				return;
			}

			case BUTTON_DELETE:
			{
				if (armed != role[0])
				{
					m_sDeleteArmed = role[0];
					m_sNotice = QM_Text.Get("QM_Roles_DeleteConfirm", Translated(role[1]));
					Refresh();
					return;
				}

				Send(QM_RoleManager.ACTION_DELETE, role[0]);
				return;
			}

			case BUTTON_UP:
			{
				if (m_iSelected > 0)
				{
					Send(QM_RoleManager.ACTION_MOVE, role[0] + "\n-1");
					m_iSelected--;
				}

				return;
			}

			case BUTTON_DOWN:
			{
				if (m_iSelected < m_aRoles.Count() - 1)
				{
					Send(QM_RoleManager.ACTION_MOVE, role[0] + "\n1");
					m_iSelected++;
				}

				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNameWriteEnter()
	{
		m_bWriting = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Enter or Esc ends typing; a changed name goes to the server. The list takes keys again a frame later, as in the
	//! arsenal browser's search.
	protected void OnNameWriteLeave(string text)
	{
		GetGame().GetCallqueue().CallLater(EndWriting, 100);
		if (m_wName)
			m_wName.SetVisible(false);

		array<string> role = SelectedRole();
		text = QM_RoleManager.CleanName(text);
		if (!role || text.IsEmpty() || text == Translated(role[1]))
			return;

		SendField(QM_RoleManager.FIELD_NAME, text);
	}

	//------------------------------------------------------------------------------------------------
	protected void EndWriting()
	{
		m_bWriting = m_NameBox && m_NameBox.IsInWriteMode();
	}
}
