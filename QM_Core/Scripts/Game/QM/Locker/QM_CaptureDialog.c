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
	//! Capture: the factions the loadout is for (Ben, 18 December 2026), one entry per spin box item: "" the own
	//! faction, "OWN, X" the own and one more, "*" every faction. Only with more than one faction in the mission.
	protected SCR_SpinBoxComponent m_FactionChoice;
	protected ref array<string> m_aFactionChoices = {};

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

		// The vertical layout around the content: "ContentLayoutContainer" is an overlay and stacked the name field
		// and the spin boxes on top of each other (ConfigurableDialog.layout:181)
		Widget container = root.FindAnyWidget("ContentVerticalLayout");
		if (!container)
			container = root.FindAnyWidget("ContentLayoutContainer");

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
		{
			AddFactionChoice(container);
			AddRoleChoice(container);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Capture: a spin box "For faction": the own faction (preselected), the own plus each other faction of the
	//! mission (playable or not), every faction. Missing with a single faction. QM_LoadoutStore reads the comma list
	//! (IsForFaction).
	protected void AddFactionChoice(Widget container)
	{
		SCR_Faction own = QM_RuleEngine.FactionOf(m_User);
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!own || !factionManager)
			return;

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		array<string> labels = {WidgetManager.Translate(own.GetFactionName())};
		m_aFactionChoices.Clear();
		m_aFactionChoices.Insert(string.Empty);
		foreach (Faction faction : factions)
		{
			SCR_Faction other = SCR_Faction.Cast(faction);
			// Every faction of the mission, also one not playable here: the unit may play it in another scenario
			// (Ben, 18 December 2026)
			if (!other || other == own)
				continue;

			m_aFactionChoices.Insert(own.GetFactionKey() + ", " + other.GetFactionKey());
			labels.Insert(WidgetManager.Translate(own.GetFactionName()) + " + " + WidgetManager.Translate(other.GetFactionName()));
		}

		if (m_aFactionChoices.Count() < 2)
		{
			m_aFactionChoices.Clear();
			return;
		}

		m_aFactionChoices.Insert(QM_RoleStore.ANY_FACTION);
		labels.Insert(QM_Text.Get("QM_CaptureDialog_EveryFaction"));
		Widget spinRoot = GetGame().GetWorkspace().CreateWidgets(SPINBOX_LAYOUT, container);
		if (spinRoot)
			m_FactionChoice = SCR_SpinBoxComponent.Cast(spinRoot.FindHandler(SCR_SpinBoxComponent));

		if (!m_FactionChoice)
		{
			m_aFactionChoices.Clear();
			return;
		}

		m_FactionChoice.SetLabel(QM_Text.Get("QM_CaptureDialog_FactionLabel"));
		foreach (string label : labels)
			m_FactionChoice.AddItem(label);

		m_FactionChoice.SetCurrentItem(0, false, false, false);
		m_FactionChoice.m_OnChanged.Insert(OnFactionChanged);
	}

	//------------------------------------------------------------------------------------------------
	//! The faction choice changed: the role list keeps only roles every chosen faction has
	protected void OnFactionChanged()
	{
		FillRoles();
	}

	//------------------------------------------------------------------------------------------------
	//! The faction keys of the current faction choice; the own faction alone without a choice
	protected void ChosenFactions(notnull array<SCR_Faction> outFactions)
	{
		outFactions.Clear();
		SCR_Faction own = QM_RuleEngine.FactionOf(m_User);
		if (!own)
			return;

		string choice;
		if (m_FactionChoice && m_aFactionChoices.IsIndexValid(m_FactionChoice.GetCurrentIndex()))
			choice = m_aFactionChoices[m_FactionChoice.GetCurrentIndex()];

		if (choice.IsEmpty())
		{
			outFactions.Insert(own);
			return;
		}

		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		array<string> keys = {};
		choice.Split(",", keys, true);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			bool chosen = choice == QM_RoleStore.ANY_FACTION;
			foreach (string key : keys)
			{
				if (key.Trim() == scrFaction.GetFactionKey())
					chosen = true;
			}

			if (chosen)
				outFactions.Insert(scrFaction);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Capture: a spin box with the QM roles of the player's faction (the role slots the deploy menu shows,
	//! QM_RoleSlotLoadout) and "Every role"; the own role is preselected. Without QM roles there is no choice.
	protected void AddRoleChoice(Widget container)
	{
		SCR_Faction faction = QM_RuleEngine.FactionOf(m_User);
		if (!GetGame().GetLoadoutManager() || !faction)
			return;

		Widget spinRoot = GetGame().GetWorkspace().CreateWidgets(SPINBOX_LAYOUT, container);
		if (spinRoot)
			m_RoleChoice = SCR_SpinBoxComponent.Cast(spinRoot.FindHandler(SCR_SpinBoxComponent));

		if (!m_RoleChoice)
			return;

		// Label left, role right (the layout's own label reads "SpinBox", SCR_ChangeableComponentBase.SetLabel)
		m_RoleChoice.SetLabel(QM_Text.Get("QM_CaptureDialog_RoleLabel"));
		if (!FillRoles())
		{
			spinRoot.RemoveFromHierarchy();
			m_RoleChoice = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the role spin box: the QM roles every chosen faction has (role slots as the deploy menu shows them,
	//! QM_RoleSlotLoadout), then "Every role"; the own role is preselected while it is in the list.
	//! \return false without QM roles
	protected bool FillRoles()
	{
		if (!m_RoleChoice)
			return false;

		string previous;
		if (m_aRoleIds.IsIndexValid(m_RoleChoice.GetCurrentIndex()))
			previous = m_aRoleIds[m_RoleChoice.GetCurrentIndex()];

		array<SCR_Faction> factions = {};
		ChosenFactions(factions);
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		array<string> names = {};
		m_aRoleIds.Clear();
		foreach (int f, SCR_Faction faction : factions)
		{
			array<ref SCR_BasePlayerLoadout> loadouts = {};
			loadoutManager.GetPlayerLoadoutsByFaction(faction, loadouts);
			array<string> ids = {};
			array<string> idNames = {};
			foreach (SCR_BasePlayerLoadout loadout : loadouts)
			{
				QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
				if (!slot || !slot.QM_IsActive() || ids.Contains(slot.QM_GetRoleId()))
					continue;

				ids.Insert(slot.QM_GetRoleId());
				idNames.Insert(WidgetManager.Translate(slot.GetLoadoutName()));
			}

			// The first faction gives the order, every further one keeps only the roles it has too
			if (f == 0)
			{
				m_aRoleIds.Copy(ids);
				names.Copy(idNames);
				continue;
			}

			for (int r = m_aRoleIds.Count() - 1; r >= 0; r--)
			{
				if (!ids.Contains(m_aRoleIds[r]))
				{
					m_aRoleIds.Remove(r);
					names.Remove(r);
				}
			}
		}

		if (m_aRoleIds.IsEmpty() && factions.Count() < 2)
			return false;

		m_aRoleIds.Insert(QM_RoleStore.ANY_FACTION);
		names.Insert(QM_Text.Get("QM_CaptureDialog_EveryRole"));
		m_RoleChoice.ClearAll();
		string own = WidgetManager.Translate(QM_ClientState.GetRoleName(m_Locker));
		int selected = names.Count() - 1;
		foreach (int i, string name : names)
		{
			m_RoleChoice.AddItem(name);
			if (!previous.IsEmpty() && m_aRoleIds[i] == previous)
				selected = i;
			else if (previous.IsEmpty() && name == own && selected == names.Count() - 1)
				selected = i;
		}

		m_RoleChoice.SetCurrentItem(selected, false, false, false);
		return true;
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

			string factionChoice;
			if (m_FactionChoice && m_aFactionChoices.IsIndexValid(m_FactionChoice.GetCurrentIndex()))
				factionChoice = m_aFactionChoices[m_FactionChoice.GetCurrentIndex()];

			controller.QM_RequestCapture(m_Locker, name, roleChoice, factionChoice);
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
