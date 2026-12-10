//! "Release arsenal" (Ben, 10 December 2026), opened from the Quartermaster toolbar dialog: switches every item on
//! for everyone and clears the role overrides of the arsenal browser, for one of three scopes (QM_ArsenalBrowser
//! RELEASE_*). Step 1 picks the scope: Y (MenuFavourite) everything, X (MenuRefresh) the chosen faction's side,
//! A (DialogConfirm) the chosen faction alone; left/right (MenuLeft/MenuRight) change the faction. Step 2 names
//! what changes and asks again: A releases, B goes back. Nothing changes before step 2.
class QM_ArsenalReleaseDialog : SCR_ConfigurableDialogUi
{
	protected static const ResourceName BASE_LAYOUT = "{E6B607B27BCC1477}UI/layouts/Menus/Dialogs/ConfigurableDialog.layout";
	protected static const string BUTTON_ALL = "qm_release_all";
	protected static const string BUTTON_SIDE = "qm_release_side";

	protected ref array<string> m_aFactions = {};
	protected int m_iFaction;

	//! Empty while the scope is picked, then RELEASE_* until confirmed
	protected string m_sScope;

	//------------------------------------------------------------------------------------------------
	static void Open()
	{
		SCR_ConfigurableDialogUiPreset preset = new SCR_ConfigurableDialogUiPreset();
		preset.m_sLayout = BASE_LAYOUT;
		preset.m_sTag = "QM_ArsenalRelease";
		preset.m_sTitle = QM_Text.Get("QM_Release_Title");
		preset.m_aButtons = new array<ref SCR_ConfigurableDialogUiButtonPreset>();
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CANCEL, "MenuBack", EConfigurableDialogUiButtonAlign.LEFT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_ALL, "MenuFavourite", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_SIDE, "MenuRefresh", EConfigurableDialogUiButtonAlign.RIGHT));
		preset.m_aButtons.Insert(QM_CaptureDialog.NewButtonPreset(BUTTON_CONFIRM, "DialogConfirm", EConfigurableDialogUiButtonAlign.RIGHT));
		CreateByPreset(preset, new QM_ArsenalReleaseDialog());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnMenuOpen(SCR_ConfigurableDialogUiPreset preset)
	{
		ReadFactions();
		array<string> labels = {QM_Text.Get("QM_ConfigDialog_Close"), QM_Text.Get("QM_Release_All"), QM_Text.Get("QM_Release_Side"), QM_Text.Get("QM_Release_Faction")};
		QM_ConfigDialog.FitToButtons(GetRootWidget(), labels, 0);

		InputManager input = GetGame().GetInputManager();
		input.AddActionListener("MenuLeft", EActionTrigger.DOWN, OnPrevious);
		input.AddActionListener("MenuRight", EActionTrigger.DOWN, OnNext);
		Show();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		InputManager input = GetGame().GetInputManager();
		input.RemoveActionListener("MenuLeft", EActionTrigger.DOWN, OnPrevious);
		input.RemoveActionListener("MenuRight", EActionTrigger.DOWN, OnNext);
		super.OnMenuClose();
	}

	//------------------------------------------------------------------------------------------------
	//! Playable factions first, as the arsenal browser; the local player's faction is chosen first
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
			m_iFaction = Math.Max(m_aFactions.Find(own.GetFactionKey()), 0);
	}

	//------------------------------------------------------------------------------------------------
	protected string ChosenFaction()
	{
		if (!m_aFactions.IsIndexValid(m_iFaction))
			return string.Empty;

		return m_aFactions[m_iFaction];
	}

	//------------------------------------------------------------------------------------------------
	//! The factions of a scope as "Bundeswehr (BWAR), United States (US)"
	protected string ScopeText(string scope)
	{
		if (scope == QM_ArsenalBrowser.RELEASE_ALL)
			return QM_Text.Get("QM_Release_ScopeAll");

		array<string> keys = {};
		QM_ArsenalBrowser.FactionsOf(scope, ChosenFaction(), keys);
		array<string> names = {};
		foreach (string key : keys)
			names.Insert(QM_Text.FactionLabel(key));

		return SCR_StringHelper.Join(", ", names);
	}

	//------------------------------------------------------------------------------------------------
	protected void Show()
	{
		bool choosing = m_sScope.IsEmpty();
		SetButtonVisible(BUTTON_ALL, choosing);
		SetButtonVisible(BUTTON_SIDE, choosing);
		if (choosing)
		{
			SetMessage(QM_Text.Get("QM_Release_Choose", QM_Text.FactionLabel(ChosenFaction()), ScopeText(QM_ArsenalBrowser.RELEASE_SIDE)));
			SetLabel(BUTTON_CANCEL, "QM_ConfigDialog_Close");
			SetLabel(BUTTON_ALL, "QM_Release_All");
			SetLabel(BUTTON_SIDE, "QM_Release_Side");
			SetLabel(BUTTON_CONFIRM, "QM_Release_Faction");
			return;
		}

		SetMessage(QM_Text.Get("QM_Release_Confirm", ScopeText(m_sScope)));
		SetLabel(BUTTON_CANCEL, "QM_Browser_Back");
		SetLabel(BUTTON_CONFIRM, "QM_Release_Do");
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
		if (button && button.GetRootWidget())
			button.GetRootWidget().SetVisible(visible);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPrevious()
	{
		Step(-1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNext()
	{
		Step(1);
	}

	//------------------------------------------------------------------------------------------------
	protected void Step(int delta)
	{
		if (!m_sScope.IsEmpty() || m_aFactions.IsEmpty())
			return;

		m_iFaction = (m_iFaction + delta + m_aFactions.Count()) % m_aFactions.Count();
		Show();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnButtonPressed(SCR_InputButtonComponent button)
	{
		super.OnButtonPressed(button);
		if (!m_sScope.IsEmpty())
			return;

		if (m_sLastPressedButtonTag == BUTTON_ALL)
			m_sScope = QM_ArsenalBrowser.RELEASE_ALL;
		else if (m_sLastPressedButtonTag == BUTTON_SIDE)
			m_sScope = QM_ArsenalBrowser.RELEASE_SIDE;
		else
			return;

		Show();
	}

	//------------------------------------------------------------------------------------------------
	//! A: step 1 picks the faction alone, step 2 releases
	override protected void OnConfirm()
	{
		if (m_sScope.IsEmpty())
		{
			m_sScope = QM_ArsenalBrowser.RELEASE_FACTION;
			Show();
			return;
		}

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestArsenal(QM_ArsenalBrowser.ACTION_RELEASE, ChosenFaction(), QM_ArsenalBrowser.EVERYONE, m_sScope);

		super.OnConfirm();
	}

	//------------------------------------------------------------------------------------------------
	//! B: step 2 goes back to step 1, step 1 closes
	override protected void OnCancel()
	{
		if (!m_sScope.IsEmpty())
		{
			m_sScope = string.Empty;
			Show();
			return;
		}

		super.OnCancel();
	}
}
