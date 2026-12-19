//! Name dialog of "Capture loadout": a text field with a suggested name, Save and Cancel. Built like the locker menu on
//! the vanilla configurable dialog (SCR_ConfigurableDialogUI.c) with its base layout ConfigurableDialog.layout and a
//! preset made in script (CreateByPreset, :148), so QM needs no dialog config of its own. The text field is the vanilla
//! WLib_EditBox.layout with SCR_EditBoxComponent, focused as SCR_EditboxDialogUi does (SCR_EditboxDialogUI.c:44); on a
//! console focusing it brings up the on-screen keyboard. The server checks the name again (QM_LockerService.CleanName).
class QM_CaptureDialog : SCR_ConfigurableDialogUi
{
	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const ResourceName EDITBOX_LAYOUT = "{0022F0B45ADBC5AC}UI/layouts/WidgetLibrary/EditBox/WLib_EditBox.layout";
	//! Faction and role choice: the vanilla toolbox with several rows and multiselection (SCR_ToolboxComponent.c:7
	//! m_bAllowMultiselection, SCR_ToolboxMultilineComponent), as the Game Master's button boxes
	protected static const ResourceName TOOLBOX_LAYOUT = "{105B85242BEE5A8D}UI/layouts/WidgetLibrary/ToolBoxes/ToolBoxMultiline.layout";
	//! A toolbox button with an image ("Image"), as SCR_ButtonBoxAttributeUIComponent.m_sButtonWithIcon, for the flags
	protected static const ResourceName FLAG_BUTTON_LAYOUT = "{0C6A9655C33FB75D}UI/layouts/Editor/Attributes/Base/ButtonImageUnderlined.layout";
	//! Capture: the dialog is wider than the vanilla 560 px (ConfigurableDialog.layout "SizeBase"), the role names
	//! did not fit three to a row (Ben, 18 December 2026)
	protected static const float CAPTURE_WIDTH = 1100;
	protected static const int FLAGS_PER_ROW = 9;
	protected static const int ROLES_PER_ROW = 2;
	//! Name without a QM role or a readable soldier type
	protected static const string DEFAULT_NAME = "Loadout";

	protected static QM_CaptureDialog s_Current;

	protected IEntity m_Locker;
	protected string m_sSuggested;
	protected SCR_EditBoxComponent m_Editbox;
	//! Enter in the text field confirms twice, through the field (m_OnConfirm) and the dialog's confirm action:
	//! the first one sends, the second is ignored (one press saved two loadouts in the 1.9.0 retest)
	protected bool m_bSent;
	//! The name reached its limit: the filter cut the text (EditBoxFilterComponent.c:118-123, SetText and then
	//! m_OnTextTooLong), and the field's change event confirmed it as if Enter had been pressed (Ben, 19 December 2026)
	protected bool m_bTooLong;
	//! Loadout management: the loadout to edit (name, factions, roles; Ben, 18 December 2026); empty: capture
	protected string m_sRenameId;
	//! Edit: the loadout's factions ("US, BWAR" or "*") and role IDs (empty: every role) to start with
	protected string m_sPresetFactions;
	protected ref array<string> m_aPresetRoles = {};
	//! Edit: roles of the loadout without a button (inactive now, or of a faction not shown). They stay on the loadout
	//! unless the admin picks "Every role" (review 19 December 2026: an edit of the name opened such a loadout to
	//! every role)
	protected ref array<string> m_aHiddenRoles = {};
	protected IEntity m_User;
	//! Capture (Ben, 18 December 2026): the factions the loadout is for, one flag per faction of the mission (several
	//! may be on), and the roles, one button per active QM role of the chosen factions (none on: every role). The
	//! message line above names what is chosen, the flags carry no text.
	protected SCR_ToolboxComponent m_FactionChoice;
	protected ref array<SCR_Faction> m_aFactions = {};
	protected SCR_ToolboxComponent m_RoleChoice;
	protected ref array<string> m_aRoleIds = {};
	protected ref array<string> m_aRoleNames = {};
	//! The last role button "Every role" is on: the loadout is for every role; it and the single roles exclude each other
	protected bool m_bEveryRole;
	//! Switching buttons from OnRoleChanged invokes OnRoleChanged again
	protected bool m_bSwitchingRoles;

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
	//! Loadout management (locker menu, X): the same dialog edits name, factions and roles of a saved loadout
	static void OpenEdit(IEntity locker, string id, string name, string factions, string roleIds)
	{
		if (s_Current)
			return;

		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_Edit";
		preset.m_sTitle = QM_Text.Get("QM_LockerMenu_EditTitle");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(NewButton(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(NewButton(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));

		QM_CaptureDialog dialog = new QM_CaptureDialog();
		dialog.m_Locker = locker;
		dialog.m_sSuggested = name;
		dialog.m_sRenameId = id;
		dialog.m_User = SCR_PlayerController.GetLocalControlledEntity();
		dialog.m_sPresetFactions = factions;
		QM_Str.SplitList(roleIds, dialog.m_aPresetRoles);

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
			{
				filter.SetCharacterLimit(QM_LockerService.NAME_MAX);
				filter.m_OnTextTooLong.Insert(OnTextTooLong);
			}
		}

		// The layout's own label reads "Editbox" (SCR_ChangeableComponentBase.SetLabel)
		m_Editbox.SetLabel(QM_Text.Get("QM_CaptureDialog_NameLabel"));
		m_Editbox.SetValue(m_sSuggested);
		m_Editbox.m_OnTextChange.Insert(OnTextChange);
		m_Editbox.m_OnConfirm.Insert(OnEditboxConfirm);
		GetGame().GetWorkspace().SetFocusedWidget(m_Editbox.GetRootWidget());
		if (m_User)
		{
			SizeLayoutWidget sizeBase = SizeLayoutWidget.Cast(root.FindAnyWidget("SizeBase"));
			if (sizeBase)
				sizeBase.SetWidthOverride(CAPTURE_WIDTH);

			SizeLayoutWidget titleSize = SizeLayoutWidget.Cast(root.FindAnyWidget("TitleSize"));
			if (titleSize)
				titleSize.SetWidthOverride(CAPTURE_WIDTH - 100);

			AddFactionChoice(container);
			AddRoleChoice(container);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Capture: one flag button per faction of the mission (also one not playable here: the unit may play it in another
	//! scenario), the own faction on. Missing with a single faction.
	protected void AddFactionChoice(Widget container)
	{
		SCR_Faction own = QM_RuleEngine.FactionOf(m_User);
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!own || !factionManager)
			return;

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		m_aFactions.Clear();
		m_aFactions.Insert(own);
		foreach (Faction faction : factions)
		{
			SCR_Faction other = SCR_Faction.Cast(faction);
			if (other && other != own)
				m_aFactions.Insert(other);
		}

		if (m_aFactions.Count() < 2)
			return;

		m_FactionChoice = NewToolbox(container, "QM_CaptureDialog_FactionLabel", FLAGS_PER_ROW, FLAG_BUTTON_LAYOUT);
		if (!m_FactionChoice)
			return;

		// AddItem rebuilds every button (SCR_ToolboxComponent.AddItem), so flags and states come after the last one
		foreach (SCR_Faction faction : m_aFactions)
			m_FactionChoice.AddItem(string.Empty);

		array<SCR_ButtonBaseComponent> buttons = {};
		m_FactionChoice.GetItems(buttons);
		foreach (int i, SCR_ButtonBaseComponent button : buttons)
		{
			ImageWidget image = ImageWidget.Cast(button.GetRootWidget().FindAnyWidget("Image"));
			ResourceName flag = m_aFactions[i].GetFactionFlag();
			if (image && !flag.IsEmpty())
			{
				image.LoadImageTexture(0, flag);
				continue;
			}

			// No flag: the faction key as text, as SCR_ButtonBoxAttributeUIComponent.DelayedInit does without an icon
			if (image)
				image.SetVisible(false);

			TextWidget text = TextWidget.Cast(button.GetRootWidget().FindAnyWidget("Text"));
			if (text)
			{
				text.SetText(m_aFactions[i].GetFactionKey());
				// "RENEGADE" overflowed the flag button (Ben, 18 December 2026); SetExactFontSize as SCR_SlotLabelsComponent.c:21
				text.SetExactFontSize(14);
				text.SetVisible(true);
			}
		}

		// Capture: the own faction; edit: the loadout's factions (the own one always, the server keeps it)
		array<string> keys = {};
		QM_Str.SplitList(m_sPresetFactions, keys);

		foreach (int f, SCR_Faction faction : m_aFactions)
		{
			if (f == 0 || m_sPresetFactions == QM_RoleStore.ANY_FACTION || keys.Contains(faction.GetFactionKey()))
				m_FactionChoice.SetItemSelected(f, true, false);
		}

		m_FactionChoice.m_OnChanged.Insert(OnFactionChanged);
	}

	//------------------------------------------------------------------------------------------------
	//! A vanilla toolbox with multiselection under the name field
	protected SCR_ToolboxComponent NewToolbox(Widget container, string labelKey, int perRow, ResourceName elementLayout = string.Empty)
	{
		Widget root = GetGame().GetWorkspace().CreateWidgets(TOOLBOX_LAYOUT, container);
		if (!root)
			return null;

		SCR_ToolboxComponent toolbox = SCR_ToolboxComponent.Cast(root.FindHandler(SCR_ToolboxComponent));
		if (!toolbox)
		{
			root.RemoveFromHierarchy();
			return null;
		}

		toolbox.m_bAllowMultiselection = true;
		if (!elementLayout.IsEmpty())
			toolbox.m_ElementLayout = elementLayout;

		SCR_ToolboxMultilineComponent multiline = SCR_ToolboxMultilineComponent.Cast(toolbox);
		if (multiline)
			multiline.SetMaxItemsInRow(perRow);

		toolbox.SetLabel(QM_Text.Get(labelKey));
		return toolbox;
	}

	//------------------------------------------------------------------------------------------------
	//! A flag switched: the role buttons follow the chosen factions
	protected void OnFactionChanged()
	{
		FillRoles();
		UpdateSummary();
	}

	//------------------------------------------------------------------------------------------------
	//! The chosen factions; the own faction alone when none is on
	protected void ChosenFactions(notnull array<SCR_Faction> outFactions)
	{
		outFactions.Clear();
		foreach (int i, SCR_Faction faction : m_aFactions)
		{
			if (m_FactionChoice && m_FactionChoice.IsItemSelected(i))
				outFactions.Insert(faction);
		}

		if (outFactions.IsEmpty())
		{
			SCR_Faction own = QM_RuleEngine.FactionOf(m_User);
			if (own)
				outFactions.Insert(own);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Capture: one button per active QM role of the chosen factions; the own role is on
	protected void AddRoleChoice(Widget container)
	{
		if (!GetGame().GetLoadoutManager() || !QM_RuleEngine.FactionOf(m_User))
			return;

		m_RoleChoice = NewToolbox(container, "QM_CaptureDialog_RoleLabel", ROLES_PER_ROW);
		if (!m_RoleChoice)
			return;

		FillRoles();
		m_RoleChoice.m_OnChanged.Insert(OnRoleChanged);
		UpdateSummary();
	}

	//------------------------------------------------------------------------------------------------
	//! "Every role" and the single roles exclude each other; nothing on means "Every role"
	protected void OnRoleChanged(SCR_ToolboxComponent toolbox, int index, bool state)
	{
		if (m_bSwitchingRoles || !m_RoleChoice)
			return;

		m_bSwitchingRoles = true;
		int everyIndex = m_aRoleIds.Count();
		if (index == everyIndex && state)
		{
			for (int i = 0; i < everyIndex; i++)
				m_RoleChoice.SetItemSelected(i, false, false);

			m_aHiddenRoles.Clear();
		}
		else if (index < everyIndex && state)
			m_RoleChoice.SetItemSelected(everyIndex, false, false);

		bool any;
		for (int r = 0; r <= everyIndex; r++)
		{
			if (m_RoleChoice.IsItemSelected(r))
				any = true;
		}

		// No button on: every role, unless hidden roles of the loadout are left
		if (!any && m_aHiddenRoles.IsEmpty())
			m_RoleChoice.SetItemSelected(everyIndex, true, false);

		m_bEveryRole = m_RoleChoice.IsItemSelected(everyIndex);
		m_bSwitchingRoles = false;
		UpdateSummary();
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the role buttons: every active QM role of the chosen factions (role slots as the deploy menu shows them,
	//! QM_RoleSlotLoadout), a name twice gets its faction. Roles that were on stay on; at first the own role is on.
	protected void FillRoles()
	{
		if (!m_RoleChoice)
			return;

		set<string> wasOn = new set<string>();
		foreach (int r, string roleId : m_aRoleIds)
		{
			if (m_RoleChoice.IsItemSelected(r))
				wasOn.Insert(roleId);
		}

		bool first = m_aRoleIds.IsEmpty();
		array<SCR_Faction> factions = {};
		ChosenFactions(factions);
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		m_aRoleIds.Clear();
		m_aRoleNames.Clear();
		array<string> factionNames = {};
		foreach (SCR_Faction faction : factions)
		{
			array<ref SCR_BasePlayerLoadout> loadouts = {};
			loadoutManager.GetPlayerLoadoutsByFaction(faction, loadouts);
			foreach (SCR_BasePlayerLoadout loadout : loadouts)
			{
				QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
				if (!slot || !slot.QM_IsActive() || m_aRoleIds.Contains(slot.QM_GetRoleId()))
					continue;

				m_aRoleIds.Insert(slot.QM_GetRoleId());
				m_aRoleNames.Insert(WidgetManager.Translate(slot.GetLoadoutName()));
				factionNames.Insert(WidgetManager.Translate(faction.GetFactionName()));
			}
		}

		array<string> labels = {};
		foreach (int n, string roleName : m_aRoleNames)
		{
			string label = roleName;
			if (CountOf(m_aRoleNames, roleName) > 1)
				label = roleName + " (" + factionNames[n] + ")";

			labels.Insert(label);
		}

		labels.Insert(QM_Text.Get("QM_CaptureDialog_EveryRoleButton"));
		m_bSwitchingRoles = true;
		m_RoleChoice.ClearAll();
		foreach (string text : labels)
			m_RoleChoice.AddItem(text);

		// Edit, first fill: the loadout's roles without a button stay hidden on it
		if (first && !m_sRenameId.IsEmpty())
		{
			m_aHiddenRoles.Clear();
			foreach (string preset : m_aPresetRoles)
			{
				if (!m_aRoleIds.Contains(preset))
					m_aHiddenRoles.Insert(preset);
			}
		}

		string own = WidgetManager.Translate(QM_ClientState.GetRoleName(m_Locker));
		bool anyOn;
		foreach (int i, string id : m_aRoleIds)
		{
			bool on = !m_bEveryRole && wasOn.Contains(id);
			if (first && !m_sRenameId.IsEmpty())
				on = m_aPresetRoles.Contains(id);
			else if (first)
				on = m_aRoleNames[i] == own;

			// A hidden role that has a button now (its faction was chosen): on, and no longer hidden
			int hiddenIndex = m_aHiddenRoles.Find(id);
			if (hiddenIndex >= 0)
			{
				on = true;
				m_aHiddenRoles.Remove(hiddenIndex);
			}

			if (on)
			{
				m_RoleChoice.SetItemSelected(i, true, false);
				anyOn = true;
			}
		}

		// "Every role" last: chosen before, or no single role on and no hidden role left
		m_bEveryRole = !anyOn && m_aHiddenRoles.IsEmpty();
		if (m_bEveryRole)
			m_RoleChoice.SetItemSelected(m_aRoleIds.Count(), true, false);

		m_bSwitchingRoles = false;
		m_RoleChoice.GetRootWidget().SetVisible(!m_aRoleIds.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountOf(notnull array<string> values, string value)
	{
		int count;
		foreach (string entry : values)
		{
			if (entry == value)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! The message line names the chosen factions and roles: the flags carry no text
	protected void UpdateSummary()
	{
		array<SCR_Faction> factions = {};
		ChosenFactions(factions);
		string factionText;
		if (m_FactionChoice && factions.Count() == m_aFactions.Count())
			factionText = QM_Text.Get("QM_CaptureDialog_EveryFaction");
		else
		{
			array<string> names = {};
			foreach (SCR_Faction faction : factions)
				names.Insert(WidgetManager.Translate(faction.GetFactionName()));

			factionText = QM_Str.Join(names);
		}

		array<string> roleNames = {};
		ChosenRoles(m_aRoleNames, roleNames);
		string roleText = QM_Str.Join(roleNames);
		if (roleText.IsEmpty())
			roleText = QM_Text.Get("QM_CaptureDialog_EveryRole");

		SetMessage(QM_Text.Get("QM_CaptureDialog_Summary", factionText, roleText));
	}

	//------------------------------------------------------------------------------------------------
	//! What the server gets: factions as "US, BWAR" or "*" (every faction on), roles as "id1, id2" or "*" (none on);
	//! empty strings without a choice (own faction, own role)
	protected void ReadChoice(out string factionChoice, out string roleChoice)
	{
		if (m_FactionChoice)
		{
			array<SCR_Faction> factions = {};
			ChosenFactions(factions);
			if (factions.Count() == m_aFactions.Count())
				factionChoice = QM_RoleStore.ANY_FACTION;
			else
			{
				array<string> keys = {};
				foreach (SCR_Faction faction : factions)
					keys.Insert(faction.GetFactionKey());

				factionChoice = QM_Str.Join(keys);
			}
		}

		if (!m_RoleChoice)
			return;

		array<string> roleIds = {};
		ChosenRoles(m_aRoleIds, roleIds);
		roleChoice = QM_Str.Join(roleIds);
		if (roleChoice.IsEmpty())
			roleChoice = QM_RoleStore.ANY_FACTION;
	}

	//------------------------------------------------------------------------------------------------
	//! The entries of values (role IDs or names, same order as the buttons) whose button is on; none with "Every role"
	protected void ChosenRoles(notnull array<string> values, notnull array<string> outChosen)
	{
		outChosen.Clear();
		if (m_bEveryRole || !m_RoleChoice)
			return;

		foreach (int i, string value : values)
		{
			if (m_RoleChoice.IsItemSelected(i))
				outChosen.Insert(value);
		}

		// Shown by their ID: they have no button and no name here
		foreach (string hidden : m_aHiddenRoles)
		{
			if (!outChosen.Contains(hidden))
				outChosen.Insert(hidden);
		}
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
		// One frame later: the too-long notice comes after the field's confirm (EditBoxFilterComponent.c:121-122)
		GetGame().GetCallqueue().CallLater(ConfirmFromField, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTextTooLong()
	{
		m_bTooLong = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Enter saves; a cut at the limit keeps the dialog open and the field in write mode
	protected void ConfirmFromField()
	{
		if (m_bTooLong)
		{
			m_bTooLong = false;
			if (m_Editbox)
				m_Editbox.ActivateWriteMode(true);

			return;
		}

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
		string factionChoice, roleChoice;
		ReadChoice(factionChoice, roleChoice);
		if (controller && !m_sRenameId.IsEmpty())
			controller.QM_RequestManage(m_Locker, QM_LockerDialog.MANAGE_EDIT, m_sRenameId, name + "\n" + factionChoice + "\n" + roleChoice);
		else if (controller)
			controller.QM_RequestCapture(m_Locker, name, roleChoice, factionChoice);

		m_bSent = true;

		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		GetGame().GetCallqueue().Remove(ConfirmFromField);
		super.OnMenuClose();
		if (s_Current == this)
			s_Current = null;
	}
}
