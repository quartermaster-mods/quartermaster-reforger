//! Name dialog of "Capture loadout": a text field with a suggested name, Save and Cancel. Built like the locker menu on
//! the vanilla configurable dialog (SCR_ConfigurableDialogUI.c) with its base layout ConfigurableDialog.layout and a
//! preset made in script (CreateByPreset, :148), so QM needs no dialog config of its own. The text field is the vanilla
//! WLib_EditBox.layout with SCR_EditBoxComponent, focused as SCR_EditboxDialogUi does (SCR_EditboxDialogUI.c:44); on a
//! console focusing it brings up the on-screen keyboard. The server checks the name again (QM_LockerService.CleanName).
class QM_CaptureDialog : SCR_ConfigurableDialogUi
{
	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName EDITBOX_LAYOUT = "{0022F0B45ADBC5AC}UI/layouts/WidgetLibrary/EditBox/WLib_EditBox.layout";
	//! Role choice (SCR_SpinBoxComponent, SCR_SpinBoxComponent.c:1)
	protected static const ResourceName SPINBOX_LAYOUT = "{C9DF0E6590F6C388}UI/layouts/WidgetLibrary/SpinBox/WLib_SpinBox.layout";
	//! Name without a QM role or a readable soldier type
	protected static const string DEFAULT_NAME = "Loadout";

	protected static QM_CaptureDialog s_Current;

	protected IEntity m_Locker;
	protected string m_sSuggested;
	protected SCR_EditBoxComponent m_Editbox;
	//! Enter in the text field confirms twice, through the field (m_OnConfirm) and the dialog's confirm action:
	//! the first one sends, the second is ignored (one press saved two loadouts in the 1.9.0 retest)
	protected bool m_bSent;
	//! Loadout management: the loadout to rename; empty: capture
	protected string m_sRenameId;
	//! Capture: the role the loadout is for, one entry per spin box item (role ID, "*" for every role)
	protected SCR_SpinBoxComponent m_RoleChoice;
	protected ref array<string> m_aRoleIds = {};
	protected IEntity m_User;

	//------------------------------------------------------------------------------------------------
	//! Opens the dialog for this locker (client, from QM_CaptureLoadoutAction)
	static void Open(IEntity locker, IEntity user)
	{
		if (s_Current)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_Capture";
		preset.m_sTitle = QM_Text.Get("QM_CaptureDialog_Title");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(NewButton(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(NewButton(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_CaptureDialog dialog = new QM_CaptureDialog();
		dialog.m_Locker = locker;
		dialog.m_sSuggested = SuggestName(locker, user);
		dialog.m_User = user;
		s_Current = dialog;
		if (!CreateByPreset(preset, dialog))
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management (locker menu, admin view): the same dialog renames a loadout
	static void OpenRename(IEntity locker, string id, string name)
	{
		if (s_Current)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_Rename";
		preset.m_sTitle = QM_Text.Get("QM_LockerMenu_RenameTitle");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(NewButton(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(NewButton(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_CaptureDialog dialog = new QM_CaptureDialog();
		dialog.m_Locker = locker;
		dialog.m_sSuggested = name;
		dialog.m_sRenameId = id;
		s_Current = dialog;
		if (!CreateByPreset(preset, dialog))
			s_Current = null;
	}

	//------------------------------------------------------------------------------------------------
	//! For other QM dialogs (QM_ConfigDialog)
	static SCR_ConfigurableDialogUiButtonPreset NewButtonPreset(string tag, string action, EConfigurableDialogUiButtonAlign align)
	{
		return NewButton(tag, action, align);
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
	//! The name of the player's QM role; without one the soldier type of the character (its name in the Game Master
	//! content browser, SCR_EditableEntityComponent.GetInfo, SCR_EditableEntityComponent.c:151), else "Loadout"
	static string SuggestName(IEntity locker, IEntity user)
	{
		string name = QM_ClientState.GetRoleName(locker);
		if (name.IsEmpty() && user)
		{
			SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.GetEditableEntity(user);
			if (editable && editable.GetInfo())
				name = editable.GetInfo().GetName();
		}

		if (!name.IsEmpty() && name.Get(0) == "#")
			name = WidgetManager.Translate(name);

		// An untranslated key is no name
		name = QM_LockerService.CleanName(name);
		if (name.IsEmpty() || name.Get(0) == "#")
			return DEFAULT_NAME;

		return name;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		Widget root = GetRootWidget();

		SCR_InputButtonComponent cancel = FindButton(BUTTON_CANCEL);
		if (cancel)
			cancel.SetLabel(QM_Text.Get("QM_CaptureDialog_Cancel"));

		SCR_InputButtonComponent confirm = FindButton(BUTTON_CONFIRM);
		if (confirm)
			confirm.SetLabel(QM_Text.Get("QM_CaptureDialog_Save"));

		Widget container = root.FindAnyWidget("ContentLayoutContainer");
		if (!container)
			return;

		Widget editboxRoot = GetGame().GetWorkspace().CreateWidgets(EDITBOX_LAYOUT, container);
		if (!editboxRoot)
			return;

		m_Editbox = SCR_EditBoxComponent.Cast(editboxRoot.FindHandler(SCR_EditBoxComponent));
		if (!m_Editbox)
			return;

		// The field takes no more than the server keeps (EditBoxFilterComponent.SetCharacterLimit, EditBoxFilterComponent.c:289)
		Widget editbox = m_Editbox.GetEditBoxWidget();
		if (editbox)
		{
			EditBoxFilterComponent filter = EditBoxFilterComponent.Cast(editbox.FindHandler(EditBoxFilterComponent));
			if (filter)
				filter.SetCharacterLimit(QM_LockerService.NAME_MAX);
		}

		m_Editbox.SetValue(m_sSuggested);
		m_Editbox.m_OnTextChange.Insert(OnTextChange);
		m_Editbox.m_OnConfirm.Insert(OnEditboxConfirm);
		GetGame().GetWorkspace().SetFocusedWidget(m_Editbox.GetRootWidget());
		if (m_sRenameId.IsEmpty())
			AddRoleChoice(container);
	}

	//------------------------------------------------------------------------------------------------
	//! Capture: a spin box with the QM roles of the player's faction (the role slots the deploy menu shows,
	//! QM_RoleSlotLoadout) and "Every role"; the own role is preselected. Without QM roles there is no choice.
	protected void AddRoleChoice(Widget container)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		SCR_Faction faction = QM_RuleEngine.FactionOf(m_User);
		if (!loadoutManager || !faction)
			return;

		array<ref SCR_BasePlayerLoadout> loadouts = {};
		loadoutManager.GetPlayerLoadoutsByFaction(faction, loadouts);
		array<string> names = {};
		foreach (SCR_BasePlayerLoadout loadout : loadouts)
		{
			QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
			if (!slot || !slot.QM_IsActive() || m_aRoleIds.Contains(slot.QM_GetRoleId()))
				continue;

			m_aRoleIds.Insert(slot.QM_GetRoleId());
			names.Insert(WidgetManager.Translate(slot.GetLoadoutName()));
		}

		if (m_aRoleIds.IsEmpty())
			return;

		Widget spinRoot = GetGame().GetWorkspace().CreateWidgets(SPINBOX_LAYOUT, container);
		if (spinRoot)
			m_RoleChoice = SCR_SpinBoxComponent.Cast(spinRoot.FindHandler(SCR_SpinBoxComponent));

		if (!m_RoleChoice)
			return;

		// Label left, role right (the layout's own label reads "SpinBox", SCR_ChangeableComponentBase.SetLabel)
		m_RoleChoice.SetLabel(QM_Text.Get("QM_CaptureDialog_RoleLabel"));
		m_aRoleIds.Insert(QM_RoleStore.ANY_FACTION);
		names.Insert(QM_Text.Get("QM_CaptureDialog_EveryRole"));
		string own = WidgetManager.Translate(QM_ClientState.GetRoleName(m_Locker));
		int selected = names.Count() - 1;
		foreach (int i, string name : names)
		{
			m_RoleChoice.AddItem(name);
			if (name == own && selected == names.Count() - 1)
				selected = i;
		}

		m_RoleChoice.SetCurrentItem(selected, false, false, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Save is off while the name is empty
	protected void OnTextChange(string text)
	{
		SCR_InputButtonComponent confirm = FindButton(BUTTON_CONFIRM);
		if (confirm)
			confirm.SetEnabled(!QM_LockerService.CleanName(text).IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	//! Enter in the text field saves as well (SCR_EditBoxComponent.m_OnConfirm, SCR_EditBoxComponent.c:318)
	protected void OnEditboxConfirm(SCR_EditBoxComponent component, string text)
	{
		OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnConfirm()
	{
		if (m_bSent)
			return;

		string name;
		if (m_Editbox)
			name = QM_LockerService.CleanName(m_Editbox.GetValue());

		if (name.IsEmpty())
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller && !m_sRenameId.IsEmpty())
			controller.QM_RequestManage(m_Locker, QM_LockerDialog.MANAGE_RENAME, m_sRenameId, name);
		else if (controller)
		{
			string roleChoice;
			if (m_RoleChoice && m_aRoleIds.IsIndexValid(m_RoleChoice.GetCurrentIndex()))
				roleChoice = m_aRoleIds[m_RoleChoice.GetCurrentIndex()];

			controller.QM_RequestCapture(m_Locker, name, roleChoice);
		}

		m_bSent = true;

		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();
		if (s_Current == this)
			s_Current = null;
	}
}
