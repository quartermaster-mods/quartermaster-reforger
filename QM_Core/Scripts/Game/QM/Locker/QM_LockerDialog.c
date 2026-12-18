//! Locker menu (M6, design: Loadout locker, optional menu; config locker.menu). One loadout at a time, paged with
//! Q/E or the shoulder buttons: its name in the header, a 3D figure wearing it, its item list grouped like the arsenal
//! category filter, and its cost. Built on the vanilla configurable dialog (SCR_ConfigurableDialogUI.c): its base
//! layout ConfigurableDialog.layout, opened through the vanilla ConfigurableDialog menu, so QM needs no menu config
//! and no layout of its own. The preset is made in script; CreateByPreset (:148) adds this object as the handler.
//! Controller: LB/RB page, A takes, B closes. Keyboard and mouse: Q/E or the arrows, Enter, Esc.
//! Loadout management (1.9.1, whoever may capture here): View/Tab switches to the admin view, which pages through every
//! loadout of the faction, inactive ones included; D-pad or arrow up/down moves the loadout in the offer order, X/R
//! switches it on or off, Y/F renames it (the capture name dialog), R3/V deletes it on the second press. The server
//! checks every action again (QM_LockerService.Manage).
class QM_LockerDialog : SCR_ConfigurableDialogUi
{
	//! The server refuses a take from further away (QM_LockerService.TakeChecked); the menu closes there as well
	static const float REACH_M = 5;

	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName TEXT_LAYOUT = "{3FF33FC224E0C76C}UI/layouts/WidgetLibrary/RichTextWidgets/RichText_BodySmall.layout";
	//! Vanilla loadout preview of the role selection: an ItemPreviewWidget named "Preview"
	protected static const ResourceName FIGURE_LAYOUT = "{55E4F7C989878CF8}UI/layouts/Menus/RoleSelection/LoadoutPreview.layout";
	//! As SCR_LoadoutPreviewComponent.m_sPreviewManager
	protected static const ResourceName PREVIEW_MANAGER = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";

	protected static const float WIDTH = 1100;
	protected static const float HEIGHT = 540;
	protected static const float FIGURE_WIDTH = 340;
	protected static const float COLUMN_GAP = 24;
	protected static const float HEADER_GAP = 12;
	protected static const float GROUP_GAP = 10;
	//! More lines than this go into two columns
	protected static const int COLUMN_LINES = 30;
	//! Prefix of a group name in the lines of ShowLines
	protected static const string HEADING = "#QM#";

	protected static QM_LockerDialog s_Current;

	//! Loadout management actions (QM_RequestManage)
	static const int MANAGE_LIST = 0;
	static const int MANAGE_UP = 1;
	static const int MANAGE_DOWN = 2;
	static const int MANAGE_ACTIVE = 3;
	static const int MANAGE_DELETE = 5;
	static const int MANAGE_PREVIEW = 6;
	//! Next role for the loadout: open, then every role of the faction in roles.json order (Ben, 10 December 2026)
	//! Name, factions and roles in one (QM_CaptureDialog.OpenEdit): text "name\nfactions\nroles"
	static const int MANAGE_EDIT = 8;
	//! Previews of the admin view come back as slot MANAGE_SLOT_BASE + index
	static const int MANAGE_SLOT_BASE = 10000;

	protected static const string BUTTON_MANAGE = "qm_manage";
	protected static const string BUTTON_UP = "qm_up";
	protected static const string BUTTON_DOWN = "qm_down";
	protected static const string BUTTON_ACTIVE = "qm_active";
	protected static const string BUTTON_DELETE = "qm_delete";
	protected static const string BUTTON_EDIT = "qm_edit";
	//! Seconds the first press of Delete stays armed
	protected static const float DELETE_ARMED_SEC = 4;

	protected bool m_bManaging;
	//! Admin view: the server's list, one entry per loadout
	protected ref array<string> m_aManageIds = {};
	protected ref array<string> m_aManageNames = {};
	protected ref array<bool> m_aManageActive = {};
	//! Role name of each loadout in the admin view (string key such as #AR-Role_Medic), empty: open to every role
	protected ref array<string> m_aManageRoles = {};
	//! Name, factions ("US, BWAR" or "*") and role IDs ("mg, at") of each loadout, for the edit dialog
	protected ref array<string> m_aManageRawNames = {};
	protected ref array<string> m_aManageFactions = {};
	protected ref array<string> m_aManageRoleIds = {};
	//! The loadout to keep selected when the next list arrives (after a move it has a new index)
	protected string m_sManageSelectId;
	protected float m_fDeleteArmed;

	protected IEntity m_Locker;
	protected int m_iSelected = -1;
	protected int m_iShownCooldown = -1;
	//! slot -> answer of the server, kept while the menu is open
	protected ref map<int, ref QM_LockerPreview> m_mPreviews = new map<int, ref QM_LockerPreview>();
	protected TextWidget m_wName;
	protected Widget m_wColumn1;
	protected Widget m_wColumn2;
	protected ItemPreviewWidget m_wFigure;
	protected SCR_InputButtonComponent m_Previous;
	protected SCR_InputButtonComponent m_Next;
	//! The faction's faces and the one picked; -1 until the player picks (the figure keeps the spawn face)
	protected ref array<ResourceName> m_aFaceHeads = {};
	protected ref array<int> m_aFaceIndices = {};
	protected int m_iFace = -1;
	//! Face row under the figure: "< Face 3/9 >" (MenuLeft/MenuRight: d-pad, arrow keys, or the mouse)
	protected Widget m_wFaceRow;
	protected TextWidget m_wFaceText;
	//! Turns the figure with stick and mouse
	protected ref QM_FigureTurn m_FigureTurn = new QM_FigureTurn();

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
		if (QM_ClientState.CanCapture(locker))
		{
			preset.m_aButtons.Insert(NewButton(BUTTON_MANAGE, "MenuConfigure", EConfigurableDialogUiButtonAlign.LEFT));
			preset.m_aButtons.Insert(NewButton(BUTTON_UP, "MenuUp", EConfigurableDialogUiButtonAlign.LEFT));
			preset.m_aButtons.Insert(NewButton(BUTTON_DOWN, "MenuDown", EConfigurableDialogUiButtonAlign.LEFT));
			preset.m_aButtons.Insert(NewButton(BUTTON_ACTIVE, "MenuRefresh", EConfigurableDialogUiButtonAlign.LEFT));
			preset.m_aButtons.Insert(NewButton(BUTTON_DELETE, "MenuDelete", EConfigurableDialogUiButtonAlign.LEFT));
			preset.m_aButtons.Insert(NewButton(BUTTON_EDIT, "MenuFilter", EConfigurableDialogUiButtonAlign.LEFT));
		}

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
	static void OnPreview(int slot, string name, int cost, string items, string appearance)
	{
		if (s_Current)
			s_Current.ReceivePreview(slot, name, cost, items, appearance);
	}

	//------------------------------------------------------------------------------------------------
	//! Answer to QM_RequestManage (QM_PlayerController): the admin view's list
	static void OnManageList(string list)
	{
		if (s_Current)
			s_Current.ReceiveManageList(list);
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
		InitFaces();
		UpdateManageButtons();
		Select(0);
		if (GetCount() == 0)
			ShowNoLoadouts();
	}

	//------------------------------------------------------------------------------------------------
	//! No loadout at this locker for the player: the menu stays open for the face choice and management, Take is off
	protected void ShowNoLoadouts()
	{
		if (m_wName)
			m_wName.SetText(string.Empty);

		ShowLines({QM_Text.Get("QM_LockerMenu_NoLoadouts")});
		UpdateTakeButton();
		UpdatePageButtons();
	}

	//------------------------------------------------------------------------------------------------
	//! Labels and visibility of the management buttons: "Manage" in the player view, the actions in the admin view
	protected void UpdateManageButtons()
	{
		SCR_InputButtonComponent manage = FindButton(BUTTON_MANAGE);
		if (!manage)
			return;

		if (m_bManaging)
			manage.SetLabel(QM_Text.Get("QM_LockerMenu_ManageDone"));
		else
			manage.SetLabel(QM_Text.Get("QM_LockerMenu_Manage"));

		bool any = m_bManaging && m_iSelected >= 0 && m_iSelected < m_aManageIds.Count();
		SetManageButton(BUTTON_UP, "QM_LockerMenu_Up", any);
		SetManageButton(BUTTON_DOWN, "QM_LockerMenu_Down", any);
		if (any && m_aManageActive[m_iSelected])
			SetManageButton(BUTTON_ACTIVE, "QM_LockerMenu_Deactivate", any);
		else
			SetManageButton(BUTTON_ACTIVE, "QM_LockerMenu_Activate", any);

		SetManageButton(BUTTON_EDIT, "QM_LockerMenu_Edit", any);
		if (m_fDeleteArmed > 0)
			SetManageButton(BUTTON_DELETE, "QM_LockerMenu_DeleteConfirm", any);
		else
			SetManageButton(BUTTON_DELETE, "QM_LockerMenu_Delete", any);

		SCR_InputButtonComponent take = FindButton(BUTTON_CONFIRM);
		if (take)
			take.SetVisible(!m_bManaging, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetManageButton(string tag, string key, bool visible)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (!button)
			return;

		button.SetLabel(QM_Text.Get(key));
		button.SetVisible(visible, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Footer buttons other than Close and Take (SCR_ConfigurableDialogUi.OnButtonPressed, SCR_ConfigurableDialogUI.c:452)
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		super.OnButtonPressed(button);

		string tag = GetButtonTag(button);
		if (tag == BUTTON_MANAGE)
		{
			SetManaging(!m_bManaging);
			return;
		}

		if (!m_bManaging || m_iSelected < 0 || m_iSelected >= m_aManageIds.Count())
			return;

		string id = m_aManageIds[m_iSelected];
		switch (tag)
		{
			case BUTTON_UP: RequestManage(MANAGE_UP, id); break;
			case BUTTON_DOWN: RequestManage(MANAGE_DOWN, id); break;
			case BUTTON_ACTIVE: RequestManage(MANAGE_ACTIVE, id); break;
			case BUTTON_EDIT: QM_CaptureDialog.OpenEdit(m_Locker, id, m_aManageRawNames[m_iSelected], m_aManageFactions[m_iSelected], m_aManageRoleIds[m_iSelected]); break;
			case BUTTON_DELETE:
			{
				if (m_fDeleteArmed > 0)
				{
					m_fDeleteArmed = 0;
					RequestManage(MANAGE_DELETE, id);
				}
				else
				{
					m_fDeleteArmed = DELETE_ARMED_SEC;
					UpdateManageButtons();
				}

				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The faces of the player's faction; the current one is the face the player wears now. With locker.faceChoice off
	//! the list stays empty, which hides the row and keeps the figure's own face
	protected void InitFaces()
	{
		m_aFaceHeads.Clear();
		m_aFaceIndices.Clear();
		m_iFace = -1;
		if (!QM_ClientState.IsFaceChoiceOn())
		{
			UpdateFaceButton();
			return;
		}

		QM_FaceService.GetFaces(SCR_FactionManager.SGetLocalPlayerFaction(), m_aFaceHeads, m_aFaceIndices);
		m_iFace = m_aFaceHeads.Find(QM_FaceService.GetHead(SCR_PlayerController.GetLocalControlledEntity()));
		QM_Log.Info("Locker", "QM_Face_List", string.Format("%1 faces, wearing face %2", m_aFaceHeads.Count(), m_iFace + 1));
		UpdateFaceButton();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFaceButton()
	{
		if (!m_wFaceRow)
			return;

		int count = m_aFaceHeads.Count();
		m_wFaceRow.SetVisible(count > 1 && !m_bManaging);
		int shown = m_iFace + 1;
		if (shown < 1)
			shown = 1;

		if (m_wFaceText)
			m_wFaceText.SetText(QM_Text.Get("QM_LockerMenu_Face", shown.ToString(), count.ToString()));
	}

	//------------------------------------------------------------------------------------------------
	//! Next face: the server sets it on the character at once and after every spawn; the figure shows it
	protected void NextFace()
	{
		StepFace(1);
	}

	//------------------------------------------------------------------------------------------------
	protected void PreviousFace()
	{
		StepFace(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void StepFace(int step)
	{
		int count = m_aFaceHeads.Count();
		if (count < 2 || m_bManaging)
			return;

		if (m_iFace < 0 && step < 0)
			m_iFace = 0;

		m_iFace = (m_iFace + step + count) % count;
		UpdateFaceButton();

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestFace(m_Locker, m_aFaceHeads[m_iFace]);

		QM_LockerPreview preview = m_mPreviews.Get(m_iSelected);
		if (preview)
			ShowFigure(preview.m_sAppearance);
	}

	//------------------------------------------------------------------------------------------------
	protected void RequestManage(int action, string id, string text = string.Empty)
	{
		m_sManageSelectId = id;
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestManage(m_Locker, action, id, text);
	}

	//------------------------------------------------------------------------------------------------
	//! Switches between the player view (the offer) and the admin view (every loadout of the faction)
	protected void SetManaging(bool managing)
	{
		m_bManaging = managing;
		m_fDeleteArmed = 0;
		m_mPreviews.Clear();
		m_iSelected = -1;
		if (managing)
		{
			m_aManageIds.Clear();
			ShowLines({QM_Text.Get("QM_LockerMenu_Loading")});
			RequestManage(MANAGE_LIST, string.Empty);
		}
		else
		{
			// The offer may have changed meanwhile: the server pushed a new one after every change
			UpdatePageButtons();
			Select(0);
			if (GetCount() == 0)
				ShowNoLoadouts();
		}

		UpdateManageButtons();
		UpdateFaceButton();
	}

	//------------------------------------------------------------------------------------------------
	//! "#AR-Role_MG, #AR-Role_AT" as "Machine-Gunner, Anti-Tank Specialist"
	protected static string TranslateList(string keys)
	{
		array<string> parts = {};
		keys.Split(",", parts, true);
		string text;
		foreach (string part : parts)
		{
			if (!text.IsEmpty())
				text += ", ";

			text += WidgetManager.Translate(part.Trim());
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected void ReceiveManageList(string list)
	{
		if (!m_bManaging)
			return;

		m_aManageIds.Clear();
		m_aManageNames.Clear();
		m_aManageActive.Clear();
		m_aManageRoles.Clear();
		m_aManageRawNames.Clear();
		m_aManageFactions.Clear();
		m_aManageRoleIds.Clear();
		array<string> lines = {};
		list.Split("\n", lines, true);
		foreach (string line : lines)
		{
			array<string> parts = {};
			line.Split("|", parts, false);
			if (parts.Count() < 3)
				continue;

			m_aManageIds.Insert(parts[0]);
			m_aManageActive.Insert(parts[1] == "1");
			m_aManageNames.Insert(parts[2]);
			string roleName;
			if (parts.Count() > 3)
				roleName = parts[3];

			m_aManageRoles.Insert(roleName);
			string factions, roleIds;
			string rawName = parts[2];
			if (parts.Count() > 6)
			{
				factions = parts[4];
				roleIds = parts[5];
				rawName = parts[6];
			}

			m_aManageRawNames.Insert(rawName);
			m_aManageFactions.Insert(factions);
			m_aManageRoleIds.Insert(roleIds);
		}

		int select = m_aManageIds.Find(m_sManageSelectId);
		if (select < 0)
			select = Math.Min(Math.Max(m_iSelected, 0), m_aManageIds.Count() - 1);

		m_mPreviews.Clear();
		m_iSelected = -1;
		m_fDeleteArmed = 0;
		UpdatePageButtons();
		if (m_aManageIds.IsEmpty())
			ShowLines({QM_Text.Get("QM_LockerMenu_NoLoadouts")});
		else
			Select(select);

		UpdateManageButtons();
	}

	//------------------------------------------------------------------------------------------------
	protected int GetCount()
	{
		if (m_bManaging)
			return m_aManageIds.Count();

		return QM_ClientState.GetOfferCount(m_Locker);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePageButtons()
	{
		bool several = GetCount() > 1;
		if (m_Previous)
			m_Previous.SetVisible(several, false);

		if (m_Next)
			m_Next.SetVisible(several, false);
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
		AlignableSlot.SetVerticalAlign(page, LayoutVerticalAlign.Stretch);

		// Header over the full width: previous, the name in the middle, next. The vanilla input buttons show the key of
		// the device in use and fire on MenuTabLeft/MenuTabRight (Q/E, LB/RB; chimeraInputCommon.conf:1770, :1829).
		Widget header = workspace.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, page);
		LayoutSlot.SetHorizontalAlign(header, LayoutHorizontalAlign.Stretch);
		LayoutSlot.SetPadding(header, 0, 0, 0, HEADER_GAP);

		m_Previous = CreatePageButton(header, "MenuTabLeft", ArrowIcon("sortArrowLeft"));
		Widget nameBox = workspace.CreateWidget(WidgetType.OverlayWidgetTypeID, WidgetFlags.VISIBLE, white, 0, header);
		LayoutSlot.SetSizeMode(nameBox, LayoutSizeMode.Fill);
		m_wName = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, nameBox));
		if (m_wName)
		{
			AlignableSlot.SetHorizontalAlign(m_wName, LayoutHorizontalAlign.Center);
			AlignableSlot.SetVerticalAlign(m_wName, LayoutVerticalAlign.Center);
			m_wName.SetColor(Color.FromInt(UIColors.CONTRAST_COLOR.PackToInt()));
		}

		m_Next = CreatePageButton(header, "MenuTabRight", ArrowIcon("sortArrowRight"));
		UpdatePageButtons();

		// Body: the figure left, the item list right in one or two columns
		Widget body = workspace.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, page);
		LayoutSlot.SetHorizontalAlign(body, LayoutHorizontalAlign.Stretch);

		SizeLayoutWidget figureSize = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, body));
		figureSize.EnableWidthOverride(true);
		figureSize.SetWidthOverride(FIGURE_WIDTH);
		figureSize.EnableHeightOverride(true);
		figureSize.SetHeightOverride(HEIGHT);
		Widget figureColumn = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, figureSize);
		AlignableSlot.SetHorizontalAlign(figureColumn, LayoutHorizontalAlign.Stretch);
		AlignableSlot.SetVerticalAlign(figureColumn, LayoutVerticalAlign.Stretch);
		Widget figureBox = workspace.CreateWidget(WidgetType.OverlayWidgetTypeID, WidgetFlags.VISIBLE, white, 0, figureColumn);
		LayoutSlot.SetSizeMode(figureBox, LayoutSizeMode.Fill);
		Widget figureRoot = workspace.CreateWidgets(FIGURE_LAYOUT, figureBox);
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

		// "< Face 3/9 >" under the figure, as the page header above
		m_wFaceRow = workspace.CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, white, 0, figureColumn);
		LayoutSlot.SetHorizontalAlign(m_wFaceRow, LayoutHorizontalAlign.Stretch);
		LayoutSlot.SetPadding(m_wFaceRow, 0, 4, 0, 0);
		SCR_InputButtonComponent previousFace = CreateNavButton(m_wFaceRow, "MenuLeft", ArrowIcon("sortArrowLeft"));
		if (previousFace)
			previousFace.m_OnActivated.Insert(PreviousFace);

		Widget faceBox = workspace.CreateWidget(WidgetType.OverlayWidgetTypeID, WidgetFlags.VISIBLE, white, 0, m_wFaceRow);
		LayoutSlot.SetSizeMode(faceBox, LayoutSizeMode.Fill);
		m_wFaceText = TextWidget.Cast(workspace.CreateWidgets(TEXT_LAYOUT, faceBox));
		if (m_wFaceText)
		{
			AlignableSlot.SetHorizontalAlign(m_wFaceText, LayoutHorizontalAlign.Center);
			AlignableSlot.SetVerticalAlign(m_wFaceText, LayoutVerticalAlign.Center);
		}

		SCR_InputButtonComponent nextFace = CreateNavButton(m_wFaceRow, "MenuRight", ArrowIcon("sortArrowRight"));
		if (nextFace)
			nextFace.m_OnActivated.Insert(NextFace);

		m_wFaceRow.SetVisible(false);

		m_wColumn1 = CreateColumn(body);
		m_wColumn2 = CreateColumn(body);
	}

	//------------------------------------------------------------------------------------------------
	//! A small vanilla navigation button (SCR_ConfigurableDialogUi.NAVIGATION_BUTTON_LAYOUT) bound to an input action
	//! Vanilla arrow icon as an image tag in the rich text label (icons_wrapperUI.imageset:1336/1341, tag format as
	//! SCR_ServerDetailsDialog.c:400); "<" vanishes as a tag start and the game font has no triangle glyphs
	protected static string ArrowIcon(string name)
	{
		return string.Format("<image set='%1' name='%2' scale='1'/>", UIConstants.ICONS_IMAGE_SET, name);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_InputButtonComponent CreatePageButton(Widget parent, string action, string label)
	{
		SCR_InputButtonComponent button = CreateNavButton(parent, action, label);
		if (!button)
			return null;

		if (action == "MenuTabLeft")
			button.m_OnActivated.Insert(OnPrevious);
		else
			button.m_OnActivated.Insert(OnNext);

		return button;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_InputButtonComponent CreateNavButton(Widget parent, string action, string label)
	{
		Widget widget = GetGame().GetWorkspace().CreateWidgets(NAVIGATION_BUTTON_LAYOUT, parent);
		if (!widget)
			return null;

		LayoutSlot.SetVerticalAlign(widget, LayoutVerticalAlign.Center);
		SCR_InputButtonComponent button = SCR_InputButtonComponent.Cast(widget.FindHandler(SCR_InputButtonComponent));
		if (!button)
			return null;

		button.SetLabel(label);
		button.SetAction(action);
		return button;
	}

	//------------------------------------------------------------------------------------------------
	protected Widget CreateColumn(Widget body)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		Widget column = workspace.CreateWidget(WidgetType.VerticalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, body);
		LayoutSlot.SetSizeMode(column, LayoutSizeMode.Fill);
		LayoutSlot.SetPadding(column, COLUMN_GAP, 0, 0, 0);
		LayoutSlot.SetVerticalAlign(column, LayoutVerticalAlign.Top);
		return column;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPrevious()
	{
		Page(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNext()
	{
		Page(1);
	}

	//------------------------------------------------------------------------------------------------
	//! One loadout back or forward, round the end
	protected void Page(int step)
	{
		int count = GetCount();
		if (count < 2)
			return;

		Select((m_iSelected + step + count) % count);
	}

	//------------------------------------------------------------------------------------------------
	protected void Select(int slot)
	{
		int count = GetCount();
		if (slot < 0 || slot >= count || slot == m_iSelected)
			return;

		m_iSelected = slot;
		m_fDeleteArmed = 0;
		UpdateTakeButton();
		UpdateManageButtons();

		if (m_wName)
		{
			string name;
			if (m_bManaging)
				name = m_aManageNames[slot];
			else
				name = QM_ClientState.GetOfferName(m_Locker, slot);

			if (name.StartsWith("#"))
				name = WidgetManager.Translate(name);

			if (count > 1)
				name += string.Format("  (%1/%2)", slot + 1, count);

			if (m_bManaging && !m_aManageActive[slot])
				name += "  " + QM_Text.Get("QM_LockerMenu_Inactive");

			if (m_bManaging)
			{
				if (m_aManageRoles[slot].IsEmpty())
					name += "  " + QM_Text.Get("QM_LockerMenu_RoleOpen");
				else
					name += "  " + QM_Text.Get("QM_LockerMenu_RoleOf", TranslateList(m_aManageRoles[slot]));
			}

			m_wName.SetText(name);
		}

		int key = slot;
		if (m_bManaging)
			key = MANAGE_SLOT_BASE + slot;

		QM_LockerPreview preview = m_mPreviews.Get(key);
		if (preview)
		{
			ShowPreview(preview);
			return;
		}

		ShowLines({QM_Text.Get("QM_LockerMenu_Loading")});
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!controller)
			return;

		if (m_bManaging)
			controller.QM_RequestManage(m_Locker, MANAGE_PREVIEW, m_aManageIds[slot], slot.ToString());
		else
			controller.QM_RequestPreview(m_Locker, slot);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReceivePreview(int slot, string name, int cost, string items, string appearance)
	{
		QM_LockerPreview preview = new QM_LockerPreview();
		preview.m_iCost = cost;
		preview.m_sItems = items;
		preview.m_sAppearance = appearance;
		preview.m_bFound = !name.IsEmpty();
		// An answer from the other view is dropped
		bool managed = slot >= MANAGE_SLOT_BASE;
		if (managed != m_bManaging)
			return;

		m_mPreviews.Set(slot, preview);

		int shown = m_iSelected;
		if (m_bManaging)
			shown = MANAGE_SLOT_BASE + m_iSelected;

		if (slot == shown)
			ShowPreview(preview);
	}

	//------------------------------------------------------------------------------------------------
	//! Cost first, then the items group by group in the order of the arsenal filter: "2× M16A2 magazine"
	protected void ShowPreview(notnull QM_LockerPreview preview)
	{
		ShowFigure(preview.m_sAppearance);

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

		// What sits in a weapon's attachment slot is an attachment, whatever the item database says (M203: equipment)
		set<string> attached = new set<string>();
		array<string> looks = {};
		preview.m_sAppearance.Split("\n", looks, true);
		foreach (string look : looks)
		{
			array<string> parts = {};
			look.Split("\t", parts, false);
			if (parts.Count() == 4 && parts[0] == "A")
				attached.Insert(parts[3]);
		}

		array<string> itemGroups = {};
		foreach (ResourceName prefab : prefabs)
		{
			// Attachments only when they sit on a weapon (the M203 is a weapon, the magazine in the rifle stays
			// ammunition); a loose attachment or optic (bayonet in its scabbard, binoculars) is equipment
			string group = QM_ArsenalFilter.GroupOf(prefab);
			bool keepsGroup = group == QM_ItemCategory.AMMO || group == QM_ItemCategory.GRENADE || group == QM_ItemCategory.EXPLOSIVE;
			if (attached.Contains(prefab) && !keepsGroup)
				group = QM_ArsenalFilter.ATTACHMENTS;
			else if (!attached.Contains(prefab) && group == QM_ArsenalFilter.ATTACHMENTS)
				group = QM_ArsenalFilter.EQUIPMENT;

			itemGroups.Insert(group);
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

				// Holders without a name of their own (canteen holder, bayonet scabbard) are parts of the vest
				if (group == QM_ArsenalFilter.CLOTHING && !QM_ArsenalFilter.HasDisplayName(prefab))
					continue;

				if (first)
				{
					lines.Insert(HEADING + QM_Text.Get("QM_Filter_" + group));
					first = false;
				}

				lines.Insert(string.Format("%1× %2", counts[i], QM_ArsenalFilter.DisplayNameOf(prefab)));
			}
		}

		ShowLines(lines);
	}

	//------------------------------------------------------------------------------------------------
	//! Up to COLUMN_LINES lines in the first column; longer lists continue in the second at a group heading
	protected void ShowLines(notnull array<string> lines)
	{
		if (!m_wColumn1 || !m_wColumn2)
			return;

		Clear(m_wColumn1);
		Clear(m_wColumn2);

		// Split at a group heading between the middle and the end of column 1; a long group (clothing) is split inside
		// and its heading repeated on top of column 2. What does not fit in two columns ends with "…"
		int split = lines.Count();
		if (split > COLUMN_LINES)
		{
			split = COLUMN_LINES;
			for (int i = lines.Count() / 2; i < COLUMN_LINES; i++)
			{
				if (lines[i].StartsWith(HEADING))
				{
					split = i;
					break;
				}
			}

			if (!lines[split].StartsWith(HEADING))
			{
				for (int i = split - 1; i >= 0; i--)
				{
					if (lines[i].StartsWith(HEADING))
					{
						lines.InsertAt(lines[i], split);
						break;
					}
				}
			}

			if (lines.Count() > split + COLUMN_LINES)
			{
				lines.Resize(split + COLUMN_LINES - 1);
				lines.Insert("…");
			}
		}

		foreach (int i, string line : lines)
		{
			Widget column = m_wColumn1;
			bool firstInColumn = i == 0;
			if (i >= split)
			{
				column = m_wColumn2;
				firstInColumn = i == split;
			}

			TextWidget text = TextWidget.Cast(GetGame().GetWorkspace().CreateWidgets(TEXT_LAYOUT, column));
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
			if (!firstInColumn)
				LayoutSlot.SetPadding(text, 0, GROUP_GAP, 0, 0);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Clear(notnull Widget column)
	{
		while (column.GetChildren())
		{
			column.GetChildren().RemoveFromHierarchy();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Dresses the preview character the way SCR_LoadoutPreviewComponent.SetPreviewedLoadout dresses an arsenal
	//! loadout (SCR_LoadoutPreviewComponent.c: preview manager 44-58, default gear removed 68, clothing 70-91, weapons
	//! and attachments 93-147, active weapon 149-162, SetPreviewItem 164), from the appearance lines of
	//! QM_LoadoutItems.EncodeAppearance. Local entities in the preview world only.
	protected void ShowFigure(string appearance)
	{
		if (!m_wFigure || appearance.IsEmpty())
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

		array<string> lines = {};
		appearance.Split("\n", lines, true);
		if (lines.IsEmpty() || !lines[0].StartsWith("P\t"))
			return;

		IEntity character = manager.ResolvePreviewEntityForPrefab(Braced(lines[0].Substring(2, lines[0].Length() - 2)));
		if (!character)
			return;

		RemoveGear(character, false);
		if (m_iFace >= 0 && m_iFace < m_aFaceHeads.Count())
			QM_FaceService.Apply(character, SCR_FactionManager.SGetLocalPlayerFaction(), m_aFaceIndices[m_iFace]);

		EquipedLoadoutStorageComponent clothing = EquipedLoadoutStorageComponent.Cast(character.FindComponent(EquipedLoadoutStorageComponent));
		EquipedWeaponStorageComponent weapons = EquipedWeaponStorageComponent.Cast(character.FindComponent(EquipedWeaponStorageComponent));
		map<string, IEntity> weaponBySlot = new map<string, IEntity>();
		IEntity firstWeapon;

		foreach (string line : lines)
		{
			array<string> parts = {};
			line.Split("\t", parts, false);
			string kind = parts[0];
			if (kind == "C" && parts.Count() == 3 && clothing)
			{
				AttachTo(clothing.GetSlot(parts[1].ToInt()), parts[2], character.GetWorld());
			}
			else if (kind == "W" && parts.Count() == 3 && weapons)
			{
				IEntity weapon = AttachTo(weapons.GetSlot(parts[1].ToInt()), parts[2], character.GetWorld());
				if (weapon)
				{
					weaponBySlot.Set(parts[1], weapon);
					if (!firstWeapon)
						firstWeapon = weapon;
				}
			}
			else if (kind == "A" && parts.Count() == 4)
			{
				IEntity owner = weaponBySlot.Get(parts[1]);
				if (!owner)
					continue;

				WeaponAttachmentsStorageComponent attachments = WeaponAttachmentsStorageComponent.Cast(owner.FindComponent(WeaponAttachmentsStorageComponent));
				if (!attachments)
					continue;

				InventoryStorageSlot slot = attachments.GetSlot(parts[2].ToInt());
				if (!slot)
					continue;

				IEntity current = slot.GetAttachedEntity();
				if (current)
				{
					if (SCR_ResourceNameUtils.GetPrefabName(current) == Braced(parts[3]))
						continue;

					delete current;
				}

				AttachTo(slot, parts[3], character.GetWorld());
			}
		}

		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (weaponManager && firstWeapon)
		{
			array<WeaponSlotComponent> weaponSlots = {};
			weaponManager.GetWeaponsSlots(weaponSlots);
			foreach (WeaponSlotComponent weaponSlot : weaponSlots)
			{
				if (weaponSlot.GetWeaponEntity() == firstWeapon)
				{
					weaponManager.SelectWeapon(weaponSlot);
					break;
				}
			}
		}

		manager.SetPreviewItem(m_wFigure, character, m_FigureTurn.SetEntity(character), true);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity AttachTo(InventoryStorageSlot slot, string prefab, BaseWorld world)
	{
		if (!slot)
			return null;

		Resource resource = Resource.Load(Braced(prefab));
		if (!resource || !resource.IsValid())
			return null;

		IEntity entity = GetGame().SpawnEntityPrefabLocal(resource, world);
		if (entity)
			slot.AttachEntity(entity);

		return entity;
	}

	//------------------------------------------------------------------------------------------------
	//! The arsenal save writes bare GUIDs ("3E18CC9634468249"); resources want "{3E18CC9634468249}"
	protected static ResourceName Braced(string prefab)
	{
		if (prefab.IsEmpty() || prefab.StartsWith("{"))
			return prefab;

		return "{" + prefab + "}";
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_LoadoutPreviewComponent.DeleteChildrens: removes the inventory items below the character
	protected void RemoveGear(IEntity entity, bool deleteRoot)
	{
		if (!entity || !entity.FindComponent(InventoryItemComponent))
			return;

		IEntity child = entity.GetChildren();
		while (child)
		{
			IEntity sibling = child.GetSibling();
			RemoveGear(child, true);
			child = sibling;
		}

		if (!entity.IsDeleted() && deleteRoot)
			delete entity;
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

		m_FigureTurn.Update(tDelta);

		if (m_fDeleteArmed > 0)
		{
			m_fDeleteArmed -= tDelta;
			if (m_fDeleteArmed <= 0)
			{
				m_fDeleteArmed = 0;
				UpdateManageButtons();
			}
		}

		// Close when the player dies, walks away or the locker is gone
		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (!m_Locker || !user || user.GetCharacterController().IsDead() || vector.Distance(user.GetOrigin(), m_Locker.GetOrigin()) > REACH_M)
			Close();
	}

	//------------------------------------------------------------------------------------------------
	//! "Take loadout" (Enter, gamepad A): the server checks everything again (QM_LockerService.TakeChecked)
	override protected void OnConfirm()
	{
		if (m_bManaging || m_iSelected < 0 || QM_ClientState.GetCooldownLeftSec() > 0)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestTake(m_Locker, m_iSelected, QM_ClientState.GetOfferName(m_Locker, m_iSelected), QM_ClientState.GetOfferId(m_Locker, m_iSelected));

		m_OnConfirm.Invoke(this);
		Close();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		m_FigureTurn.Close();

		super.OnMenuClose();
		if (s_Current == this)
			s_Current = null;
	}
}

//! One answer of the server for the locker menu
class QM_LockerPreview
{
	int m_iCost = -1;
	string m_sItems;
	string m_sAppearance;
	bool m_bFound;
}

