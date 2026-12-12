//! The Quartermaster button in the Game Master's toolbar (design: Reload the QM files at runtime, how the Game Master
//! reaches it). It opens a small vanilla configurable dialog with "Reload QM files", the arsenal browser and the role
//! manager; the settings page saves itself with the vanilla "Save and close" (QM_ConfigReload.ScheduleSave_S). The QM settings themselves are on the QM page of the vanilla game settings
//! (QM_SettingsEditorAttributes). The button is a vanilla toolbar action from QM_ToolbarActions.conf that QM appends
//! at runtime after the edit mode's tools (EditToolbar.conf), no vanilla toolbar
//! config is overridden.
class QM_ConfigMenu
{
	//! SCR_EditorActionList with QM_QuartermasterToolbarAction
	static const ResourceName TOOLBAR_CONFIG = "{ADBC7D53F03557E0}Configs/Editor/QM_ToolbarActions.conf";

	static const int ACTION_RELOAD = 1;
	//! Repair loadouts: take items no loaded mod provides out of loadouts.json (QM_LoadoutStore.RepairMissing)
	static const int ACTION_REPAIR = 2;

	//------------------------------------------------------------------------------------------------
	//! \return the toolbar action list, null if the config is missing
	static SCR_EditorActionList LoadToolbarList()
	{
		// As SCR_XPHandlerComponent.c:1039-1040
		Resource container = BaseContainerTools.LoadContainer(TOOLBAR_CONFIG);
		if (!container || !container.IsValid())
		{
			QM_Log.Warn("Config", "QM_Settings_AttributesMissing", "cannot load " + TOOLBAR_CONFIG);
			return null;
		}

		return SCR_EditorActionList.Cast(BaseContainerTools.CreateInstanceFromContainer(container.GetResource().ToBaseContainer()));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a Game Master asked for a reload. gm.settingsAccess decides who may
	//! (QM_Config.MayUseSettings); the player gets a notice with the result.
	static void HandleAction_S(int playerId, int action)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!QM_Config.Get().MayUseSettings(playerId))
		{
			QM_Log.Warn("Config", "QM_Gm_NotAllowed", string.Format("player %1 asked for QM config action %2, gm.settingsAccess '%3' does not allow it", playerId, action, QM_Config.Get().m_sGmSettingsAccess));
			if (controller)
				controller.QM_Notify("QM_Gm_NotAllowed");

			return;
		}

		if (action == ACTION_REPAIR)
		{
			int items;
			int changed = QM_LoadoutStore.Get().RepairMissing(items);
			if (changed > 0)
				QM_LockerService.PushOffers();

			QM_Log.Info("Locker", "QM_Loadouts_Repaired", string.Format("player %1: %2 loadouts repaired, %3 items taken out (loadouts.json.bak keeps the old file)", playerId, changed, items));
			if (controller)
				controller.QM_Notify("QM_Loadouts_RepairedNotice", changed.ToString(), items.ToString());

			return;
		}

		if (action == ACTION_RELOAD)
		{
			string refused;
			bool loaded = QM_ConfigReload.ReloadAll_S(playerId, refused);
			if (controller)
			{
				if (loaded)
					controller.QM_Notify("QM_Config_ReloadedNotice");
				else
					controller.QM_Notify("QM_Config_ReloadRefusedNotice", refused);
			}

			return;
		}
	}
}

//! Toolbar button "Quartermaster": opens QM_ConfigDialog on the Game Master's machine
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class QM_QuartermasterToolbarAction : SCR_EditorToolbarAction
{
	//------------------------------------------------------------------------------------------------
	//! Client only, as SCR_GlobalAttributesToolbarAction.c: the dialog asks the server itself
	override bool IsServer()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return GetGame().GetGameMode() != null;
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		// Only while the Game Master is selecting, as SCR_GlobalAttributesToolbarAction.c
		SCR_StatesEditorComponent statesManager = SCR_StatesEditorComponent.Cast(SCR_StatesEditorComponent.GetInstance(SCR_StatesEditorComponent));
		if (statesManager && statesManager.GetState() != EEditorState.SELECTING)
			return;

		QM_ConfigDialog.Open();
	}
}

//! The dialog behind the toolbar button: Close (B / Esc), Reload QM files (A / Enter),
//! Arsenal (Y / F, MenuFavourite): the arsenal browser (QM_ArsenalBrowserDialog), Roles (Menu / X, MenuFilter
//! chimeraInputCommon.conf:3665): the role manager (QM_RoleManagerDialog)
class QM_ConfigDialog : SCR_ConfigurableDialogUi
{
	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const string BUTTON_ARSENAL = "arsenal";
	protected static const string BUTTON_ROLES = "roles";
	protected static const string BUTTON_RELEASE = "release";
	protected static const string BUTTON_REPAIR = "repair";

	//------------------------------------------------------------------------------------------------
	static void Open()
	{
		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_Config";
		preset.m_sTitle = QM_Text.Get("QM_ConfigDialog_Title");
		preset.m_sMessage = QM_Text.Get("QM_ConfigDialog_Message");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_ROLES, "MenuFilter", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_REPAIR, "MenuDelete", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_RELEASE, "MenuRefresh", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_ARSENAL, "MenuFavourite", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));
		CreateByPreset(preset, new QM_ConfigDialog());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		SetLabel(BUTTON_CANCEL, "QM_ConfigDialog_Close");
		SetLabel(BUTTON_ARSENAL, "QM_ConfigDialog_Arsenal");
		SetLabel(BUTTON_ROLES, "QM_ConfigDialog_Roles");
		SetLabel(BUTTON_RELEASE, "QM_ConfigDialog_Release");
		SetLabel(BUTTON_REPAIR, "QM_ConfigDialog_Repair");
		array<string> keys = {"QM_ConfigDialog_Close", "QM_ConfigDialog_Arsenal", "QM_ConfigDialog_Roles", "QM_ConfigDialog_Release", "QM_ConfigDialog_Repair", "QM_ConfigDialog_Reload"};
		array<string> labels = {};
		foreach (string key : keys)
			labels.Insert(QM_Text.Get(key));

		FitToButtons(GetRootWidget(), labels, 0);
		SetLabel(BUTTON_CONFIRM, "QM_ConfigDialog_Reload");
	}

	//------------------------------------------------------------------------------------------------
	//! Widens a vanilla configurable dialog so its footer buttons do not overlap (Ben, 10 December 2026: five buttons
	//! ran into each other). The width follows the label texts in the game language: about 9 units a character, 75
	//! for the key icon and gap of each button, 100 for the margins; never narrower than minWidth or the vanilla 750.
	static void FitToButtons(Widget root, notnull array<string> labels, float minWidth)
	{
		if (!root)
			return;

		float width = 100;
		foreach (string label : labels)
			width += label.Length() * 9 + 75;

		width = Math.Clamp(width, Math.Max(minWidth, 750), 1800);
		SizeLayoutWidget sizeBase = SizeLayoutWidget.Cast(root.FindAnyWidget("SizeBase"));
		if (sizeBase)
			sizeBase.SetWidthOverride(width);

		SizeLayoutWidget titleSize = SizeLayoutWidget.Cast(root.FindAnyWidget("TitleSize"));
		if (titleSize)
			titleSize.SetWidthOverride(width - 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetLabel(string tag, string key)
	{
		SCR_InputButtonComponent button = FindButton(tag);
		if (button)
			button.SetLabel(QM_Text.Get(key));
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnConfirm()
	{
		Request(QM_ConfigMenu.ACTION_RELOAD);
		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		super.OnButtonPressed(button);
		if (m_sLastPressedButtonTag == BUTTON_ARSENAL)
		{
			// The browser opens after this dialog is gone, one vanilla dialog at a time
			Close();
			GetGame().GetCallqueue().CallLater(QM_ArsenalBrowserDialog.Open, 300);
			return;
		}

		if (m_sLastPressedButtonTag == BUTTON_ROLES)
		{
			Close();
			GetGame().GetCallqueue().CallLater(QM_RoleManagerDialog.Open, 300);
			return;
		}

		if (m_sLastPressedButtonTag == BUTTON_REPAIR)
		{
			Request(QM_ConfigMenu.ACTION_REPAIR);
			Close();
			return;
		}

		if (m_sLastPressedButtonTag == BUTTON_RELEASE)
		{
			Close();
			GetGame().GetCallqueue().CallLater(QM_ArsenalReleaseDialog.Open, 300);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Request(int action)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestConfigAction(action);
	}
}

//! Appends the Quartermaster button to the toolbar of the edit mode, once per prefab data, on every machine in
//! the same order (actions are addressed by index, SCR_BaseActionsEditorComponent.c:47-52). The sorted list is
//! built in the class constructor (SCR_BaseActionsEditorComponent.c:85-140); QM inserts right after the tools button
//! "Delete destroyed" before the toolbar is shown.
modded class SCR_ToolbarActionsEditorComponentClass
{
	protected bool m_bQM_ToolbarChecked;

	//! The appended action lives here; m_ActionsSorted only points to it
	protected ref SCR_EditorActionList m_QM_ToolbarActions;

	//------------------------------------------------------------------------------------------------
	void QM_AppendToolbarAction()
	{
		if (m_bQM_ToolbarChecked)
			return;

		m_bQM_ToolbarChecked = true;

		// Only the edit mode toolbar: after its tools button "Delete destroyed" (EditToolbar.conf:54-61, group TOOLS)
		int after = -1;
		foreach (int i, SCR_BaseEditorAction action : m_ActionsSorted)
		{
			if (SCR_DeleteDestroyedToolbarAction.Cast(action))
				after = i;
		}

		if (after < 0)
			return;

		m_QM_ToolbarActions = QM_ConfigMenu.LoadToolbarList();
		if (!m_QM_ToolbarActions || !m_QM_ToolbarActions.m_Actions)
			return;

		foreach (SCR_BaseEditorAction qmAction : m_QM_ToolbarActions.m_Actions)
		{
			after++;
			m_ActionsSorted.InsertAt(qmAction, after);
		}
	}
}

modded class SCR_ToolbarActionsEditorComponent
{
	//------------------------------------------------------------------------------------------------
	override void EOnEditorInit()
	{
		QM_AppendToolbarAction();
		super.EOnEditorInit();
	}

	//------------------------------------------------------------------------------------------------
	override void EOnEditorInitServer()
	{
		QM_AppendToolbarAction();
		super.EOnEditorInitServer();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_AppendToolbarAction()
	{
		SCR_ToolbarActionsEditorComponentClass data = SCR_ToolbarActionsEditorComponentClass.Cast(GetEditorComponentData());
		if (data)
			data.QM_AppendToolbarAction();
	}
}
