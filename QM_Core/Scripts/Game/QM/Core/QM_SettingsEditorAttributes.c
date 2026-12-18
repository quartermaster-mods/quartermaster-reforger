//! The QM page in the Game Master's game settings (design: QM settings page in the Game Master, M6/1.9.1).
//! The attributes are global attributes: the item is the game mode, as the vanilla game settings
//! (SCR_LoadoutSupplyCostMultiplierEditorAttribute.c, ReadVariable casts the item to SCR_BaseGameMode). They are
//! server attributes (SCR_BaseEditorAttribute.c:8, m_bIsServer defaults to 1): the server reads quartermaster.json
//! values, the client only shows them. A change applies at once (QM_ConfigReload.ScheduleApply_S) and the vanilla
//! "Save and close" writes quartermaster.json with a .bak (QM_ConfigReload.ScheduleSave_S; Ben, 10 December 2026: a
//! separate "Save to server" button was overlooked). QM appends the list at runtime (QM_AppendLockerAttributes in QM_LockerEditorAttributes.c), no vanilla
//! config is overridden. gm.rights "settings" decides whether the page shows.
//! Each attribute names its quartermaster.json key in QM_SettingsAttributes.conf (m_sQM_Key); texts follow the key:
//! #QM_Setting_<key with _ for .>_Name, _Description and, for choices, _<value>.
class QM_SettingsEditorAttributes
{
	//! SCR_EditorAttributeList with the settings attributes
	static const ResourceName CONFIG = "{62D36E67219B920E}Configs/Editor/QM_SettingsAttributes.conf";
	//! The global "Quartermaster" category (m_bIsGlobalAttributeCategory, as GameSettings.conf)
	static const ResourceName CATEGORY = "{3A86DFA08736FA46}Configs/Editor/AttributeCategories/QM_Quartermaster.conf";
	//! Third page "QM loadouts" (Ben, 18 December 2026): the loadout settings, so the main page stays short with ACE
	static const ResourceName CATEGORY_LOADOUTS = "{F8567D439766A254}Configs/Editor/AttributeCategories/QM_Loadouts.conf";
	//! Keys on the loadouts page (CategoryFor); every locker.* key too
	static const string LOADOUT_SETTINGS = "arsenal.ifak kits.withoutRoles kits.items radio capture.allowed";

	//! Layouts of the vanilla game settings (Edit.conf: checkbox :252, slider :260) and button boxes
	static const ResourceName LAYOUT_CHECKBOX = "{D0F3CE0C63A5AEBB}UI/layouts/Editor/Attributes/AttributePrefabs/AttributePrefab_Checkbox.layout";
	static const ResourceName LAYOUT_SLIDER = "{680E4985E42137FB}UI/layouts/Editor/Attributes/AttributePrefabs/AttributePrefab_Slider.layout";
	//! Button box with several buttons on at once (Edit.conf, SCR_ArsenalEnabledTypesEditorAttribute)
	static const ResourceName LAYOUT_MULTI = "{6E34D64D72CAB7DC}UI/layouts/Editor/Attributes/AttributePrefabs/AttributePrefab_ButtonBox_MultiSelection.layout";

	//------------------------------------------------------------------------------------------------
	//! Server: may the editor's player see and change the settings (gm.settingsAccess)? Clients show what the server
	//! sends. gm.settingsAccess itself is shown to admins only, so a Game Master cannot widen their own access.
	//! Settings that only act with QM roles on (Ben, 11 December 2026: settings clean-up, dependent settings)
	static const string ROLE_SETTINGS = "roles.limitScope deploy.roleOnMap roles.lockAfterFirstChoice locker.takeAssignsRole locker.showLoadouts";
	//! Settings that only act with the inventory guard on
	static const string GUARD_SETTINGS = "arsenal.guardPickups";

	//! Settings shown indented with the vanilla arrow under the setting above them that they depend on (Ben,
	//! 18 December 2026); QM_SettingsAttributes.conf keeps each right under its parent
	static const string SUB_SETTINGS = "roles.limitScope deploy.roleOnMap roles.lockAfterFirstChoice kits.withoutRoles setup.radio arsenal.guardPickups";

	//------------------------------------------------------------------------------------------------
	//! Greys out (or enables) the open page's settings named in keys (space-separated). Vanilla's SetAttributeEnabled
	//! finds an attribute by its exact class (SCR_AttributesManagerEditorComponent.c SetAttributeEnabled), while QM's
	//! settings share three classes and name their key; so QM walks the edited attributes (GetEditedAttributes) and
	//! calls the same SCR_BaseEditorAttribute.Enable (SCR_BaseEditorAttribute.c:172). A greyed setting is not saved (ConfirmEditing skips !IsEnabled).
	static void EnableKeys(notnull SCR_AttributesManagerEditorComponent manager, string keys, bool enabled)
	{
		array<SCR_BaseEditorAttribute> attributes = {};
		FindKeys(manager, keys, attributes);
		foreach (SCR_BaseEditorAttribute attribute : attributes)
		{
			attribute.Enable(enabled);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Marks the open page's SUB_SETTINGS as sub attributes: the vanilla row shows its SubAttributeIndicator
	//! (SCR_BaseEditorAttribute.c:189, SCR_BaseEditorAttributeUIComponent.c:258, as SCR_WindAutomaticEditorAttribute.c:26).
	//! Called when the page opens; marking twice changes nothing.
	static void MarkSubSettings(notnull SCR_AttributesManagerEditorComponent manager)
	{
		array<SCR_BaseEditorAttribute> attributes = {};
		FindKeys(manager, SUB_SETTINGS, attributes);
		foreach (SCR_BaseEditorAttribute attribute : attributes)
		{
			if (!attribute.GetIsSubAttribute())
				attribute.SetAsSubAttribute();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The open page's QM settings named in keys (space-separated)
	protected static void FindKeys(notnull SCR_AttributesManagerEditorComponent manager, string keys, notnull array<SCR_BaseEditorAttribute> outAttributes)
	{
		array<SCR_BaseEditorAttribute> attributes = {};
		manager.GetEditedAttributes(attributes);
		foreach (SCR_BaseEditorAttribute attribute : attributes)
		{
			string key;
			QM_SettingToggleEditorAttribute toggle = QM_SettingToggleEditorAttribute.Cast(attribute);
			QM_SettingChoiceEditorAttribute choice = QM_SettingChoiceEditorAttribute.Cast(attribute);
			QM_SettingNumberEditorAttribute number = QM_SettingNumberEditorAttribute.Cast(attribute);
			QM_SetupChoiceEditorAttribute setupChoice = QM_SetupChoiceEditorAttribute.Cast(attribute);
			if (setupChoice)
				key = "setup." + setupChoice.QM_GetKey();
			else if (toggle)
				key = toggle.QM_GetKey();
			else if (choice)
				key = choice.QM_GetKey();
			else if (number)
				key = number.QM_GetKey();

			if (!key.IsEmpty() && (" " + keys + " ").Contains(" " + key + " "))
				outAttributes.Insert(attribute);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool MayEdit(SCR_AttributesManagerEditorComponent manager, string key)
	{
		if (!QM_Authority.IsAuthority())
			return true;

		// SCR_BaseEditorComponent.c:459, SCR_EditorManagerEntity.c:509
		if (!manager || !manager.GetManager())
			return false;

		int playerId = manager.GetManager().GetPlayerID();
		if (!QM_Config.Get().MayUseSettings(playerId))
			return false;

		// Admins only, so a Game Master cannot widen their own access
		if (key == "gm.settingsAccess" || key.StartsWith("gm.rights."))
			return QM_RuleEngine.IsServerAdmin(playerId);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The page a settings key belongs to: the loadouts page for LOADOUT_SETTINGS and locker.*, else the main page
	static ResourceName CategoryFor(string key)
	{
		array<string> keys = {};
		LOADOUT_SETTINGS.Split(" ", keys, true);
		if (keys.Contains(key) || key.StartsWith("locker."))
			return CATEGORY_LOADOUTS;

		return CATEGORY;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the string key part for a quartermaster.json key ("cost.mode" -> "QM_Setting_cost_mode")
	static string TextKey(string key)
	{
		string text = key;
		text.Replace(".", "_");
		return "#QM_Setting_" + text;
	}

	//------------------------------------------------------------------------------------------------
	//! The values a choice offers, in button order. A local list, no static table (CLAUDE.md rule 3).
	static void GetChoices(string key, notnull array<string> outValues)
	{
		outValues.Clear();
		switch (key)
		{
			case "cost.mode": outValues.Copy({"auto", "free", "conflict", "supplies", "fixed"}); break;
			case "locker.showLoadouts": outValues.Copy({"role", "all"}); break;
			case "capture.allowed": outValues.Copy({"admin", "gm", "both", "everyone"}); break;
			case "gm.settingsAccess": outValues.Copy({QM_Config.SETTINGS_ADMIN, QM_Config.SETTINGS_BOTH, QM_Config.SETTINGS_NONE}); break;
			case "roles.limitScope": outValues.Copy({"none", "group", "faction"}); break;
			case "arsenal.guard": outValues.Copy({QM_Config.GUARD_REMOVE, QM_Config.GUARD_LOG, QM_Config.GUARD_OFF}); break;
			case "arsenal.ammo": outValues.Copy({QM_Config.AMMO_ROLE, QM_Config.AMMO_CARRIED, QM_Config.AMMO_FACTION, QM_Config.AMMO_ALL}); break;
			case "arsenal.enemyWeapons": outValues.Copy({QM_Config.ENEMY_ALLOW, QM_Config.ENEMY_PICKUP, QM_Config.ENEMY_BLOCK}); break;
			case "arsenal.enemyClothing": outValues.Copy({QM_Config.ENEMY_ALLOW, QM_Config.ENEMY_BLOCK}); break;
			case "ui.playerListRoles": outValues.Copy({QM_Config.PLAYER_LIST_OFF, QM_Config.PLAYER_LIST_FACTION, QM_Config.PLAYER_LIST_ALL}); break;
			case "spawn.radioBackpack": outValues.Copy({"off", "group", "faction"}); break;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Single values greyed out on the open page (QM_ButtonBoxAttributeUI): arsenal.ammo "Own role" while QM roles are
	//! off, there is no role then (Ben, 18 December 2026). The other values keep acting without roles.
	static bool IsChoiceEnabled(string key, string value)
	{
		if (key == "arsenal.ammo" && value == QM_Config.AMMO_ROLE)
			return QM_SettingToggleEditorAttribute.QM_PageRolesOn();

		return true;
	}

	protected static ref ScriptInvoker s_OnChoicesChanged;

	//------------------------------------------------------------------------------------------------
	//! Invoked when a switch on the open page changes which single values are greyed out
	static ScriptInvoker GetOnChoicesChanged()
	{
		if (!s_OnChoicesChanged)
			s_OnChoicesChanged = new ScriptInvoker();

		return s_OnChoicesChanged;
	}

	//------------------------------------------------------------------------------------------------
	static void LogChange(int playerId, string key, string value)
	{
		QM_Log.Info("Config", "QM_Config_Changed", string.Format("player %1 (%2) set %3 to %4 (live, saved to quartermaster.json with this confirmation)", playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), key, value));
		QM_ConfigReload.ScheduleSave_S(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Loads the attribute list once and fills in texts, category and layout. \return null if the config is missing
	static SCR_EditorAttributeList LoadList()
	{
		// As SCR_XPHandlerComponent.c:1039-1040
		Resource container = BaseContainerTools.LoadContainer(CONFIG);
		if (!container || !container.IsValid())
		{
			QM_Log.Warn("Config", "QM_Settings_AttributesMissing", "cannot load " + CONFIG);
			return null;
		}

		SCR_EditorAttributeList list = SCR_EditorAttributeList.Cast(BaseContainerTools.CreateInstanceFromContainer(container.GetResource().ToBaseContainer()));
		if (!list)
			return null;

		for (int i = 0, count = list.GetAttributesCount(); i < count; i++)
		{
			QM_SettingChoiceEditorAttribute choice = QM_SettingChoiceEditorAttribute.Cast(list.GetAttribute(i));
			if (choice)
				choice.QM_Setup();

			QM_SettingToggleEditorAttribute toggle = QM_SettingToggleEditorAttribute.Cast(list.GetAttribute(i));
			if (toggle)
				toggle.QM_Setup();

			QM_SettingNumberEditorAttribute number = QM_SettingNumberEditorAttribute.Cast(list.GetAttribute(i));
			if (number)
				number.QM_Setup();

			// The base kit radio (Ben, 19 December 2026): a setup question shown under the base kit items
			QM_SetupChoiceEditorAttribute setupChoice = QM_SetupChoiceEditorAttribute.Cast(list.GetAttribute(i));
			if (setupChoice)
				setupChoice.QM_Setup();

			QM_KitItemsEditorAttribute kitItems = QM_KitItemsEditorAttribute.Cast(list.GetAttribute(i));
			if (kitItems)
				kitItems.QM_Setup();

			QM_IfakItemsEditorAttribute ifakItems = QM_IfakItemsEditorAttribute.Cast(list.GetAttribute(i));
			if (ifakItems)
				ifakItems.QM_Setup();
		}

		return list;
	}
}

//! A quartermaster.json value with a few fixed choices: one button per value
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_SettingChoiceEditorAttribute : SCR_BasePresetsEditorAttribute
{
	[Attribute(desc: "quartermaster.json key, for example cost.mode")]
	protected string m_sQM_Key;

	//------------------------------------------------------------------------------------------------
	string QM_GetKey()
	{
		return m_sQM_Key;
	}

	//------------------------------------------------------------------------------------------------
	//! arsenal.guard "off" greys out the pickup check, which only acts with the guard on
	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		super.UpdateInterlinkedVariables(var, manager, isInit);
		if (!manager || !var || m_sQM_Key != "arsenal.guard")
			return;

		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_sQM_Key, values);
		bool guardOn = values.IsIndexValid(var.GetInt()) && values[var.GetInt()] != QM_Config.GUARD_OFF;
		QM_SettingsEditorAttributes.EnableKeys(manager, QM_SettingsEditorAttributes.GUARD_SETTINGS, guardOn);
	}


	//------------------------------------------------------------------------------------------------
	//! Global attributes may be listed more than once per class (SCR_BaseEditorAttribute.c:101-107); every QM
	//! setting uses one of three classes and names its key in the config
	override bool BoolAllowDuplicate()
	{
		return true;
	}
	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		string text = QM_SettingsEditorAttributes.TextKey(m_sQM_Key);
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(text + "_Name", text + "_Description");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor(m_sQM_Key);

		if (m_Layout.IsEmpty())
			m_Layout = QM_LockerEditorAttributes.LAYOUT_SELECTION;

		m_bUseIcon = false;
		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_sQM_Key, values);
		m_iButtonsOnRow = Math.ClampInt(values.Count(), 1, 5);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return null;

		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_sQM_Key, values);
		int index = values.Find(QM_Config.Get().GetSettingText(m_sQM_Key));
		if (index < 0)
			index = 0;

		return SCR_BaseEditorAttributeVar.CreateInt(index);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return;

		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_sQM_Key, values);
		int index = var.GetInt();
		if (!values.IsIndexValid(index))
			return;

		QM_Config config = QM_Config.Get();
		if (config.GetSettingText(m_sQM_Key) == values[index] || !config.SetSettingText(m_sQM_Key, values[index]))
			return;

		QM_SettingsEditorAttributes.LogChange(playerID, m_sQM_Key, values[index]);
		QM_ConfigReload.ScheduleApply_S();
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();

		string text = QM_SettingsEditorAttributes.TextKey(m_sQM_Key);
		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_sQM_Key, values);
		foreach (int i, string value : values)
		{
			SCR_EditorAttributeFloatStringValueHolder holder = new SCR_EditorAttributeFloatStringValueHolder();
			holder.SetName(text + "_" + value);
			holder.SetFloatValue(i);
			m_aValues.Insert(holder);
		}
	}
}

//! A quartermaster.json switch: a checkbox
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_SettingToggleEditorAttribute : SCR_BaseEditorAttribute
{
	[Attribute(desc: "quartermaster.json key, for example locker.menu")]
	protected string m_sQM_Key;

	//------------------------------------------------------------------------------------------------
	string QM_GetKey()
	{
		return m_sQM_Key;
	}


	//------------------------------------------------------------------------------------------------
	//! Global attributes may be listed more than once per class (SCR_BaseEditorAttribute.c:101-107); every QM
	//! setting uses one of three classes and names its key in the config
	override bool BoolAllowDuplicate()
	{
		return true;
	}
	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		string text = QM_SettingsEditorAttributes.TextKey(m_sQM_Key);
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(text + "_Name", text + "_Description");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor(m_sQM_Key);

		if (m_Layout.IsEmpty())
			m_Layout = QM_SettingsEditorAttributes.LAYOUT_CHECKBOX;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return null;

		// Mod compatibility switches show only while their mod is loaded, found by its parent prefab
		if (m_sQM_Key == "arsenal.compatBonItems" && !Resource.Load("{" + QM_RuleEngine.BON_ANIMATION_ITEM_BASE + "}Prefabs/AnimatorItems/AnimationPlayerItem_Base.et").IsValid())
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(QM_Config.Get().GetSettingBool(m_sQM_Key));
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return;

		bool value = var.GetBool();
		QM_Config config = QM_Config.Get();
		if (config.GetSettingBool(m_sQM_Key) == value || !config.SetSettingBool(m_sQM_Key, value))
			return;

		QM_SettingsEditorAttributes.LogChange(playerID, m_sQM_Key, value.ToString());
		// The whitelist profiles get the pistol group when the rule store loads
		if (m_sQM_Key == "arsenal.sidearmForAll")
			QM_RuleStore.ReloadFile();

		QM_ConfigReload.ScheduleApply_S();
	}

	//------------------------------------------------------------------------------------------------
	//! roles.enabled greys out kits.withoutRoles (it only acts with roles off), as vanilla
	//! SCR_RespawnEnabledEditorAttribute.c:21 greys out the respawn time. Base kit items act with roles on or with
	//! kits.withoutRoles, so both switches decide whether they are greyed out (Ben, 11 December 2026); the page reports
	//! each switch at opening (isInit) and on every change, so the two remembered states are those shown on the page.
	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		super.UpdateInterlinkedVariables(var, manager, isInit);
		if (!manager)
			return;

		if (isInit)
			QM_SettingsEditorAttributes.MarkSubSettings(manager);

		if (m_sQM_Key == "roles.enabled")
		{
			s_bQM_PageRolesOn = var && var.GetBool();
			manager.SetAttributeEnabled(QM_KitsWithoutRolesEditorAttribute, !s_bQM_PageRolesOn);
			QM_SettingsEditorAttributes.EnableKeys(manager, QM_SettingsEditorAttributes.ROLE_SETTINGS, s_bQM_PageRolesOn);
			// Without QM roles every medical item is free: the IFAK list does nothing then
			manager.SetAttributeEnabled(QM_IfakItemsEditorAttribute, s_bQM_PageRolesOn);
			QM_SettingsEditorAttributes.GetOnChoicesChanged().Invoke();
		}
		else if (m_sQM_Key == "kits.withoutRoles")
			s_bQM_PageKitsWithoutRoles = var && var.GetBool();
		else
			return;

		manager.SetAttributeEnabled(QM_KitItemsEditorAttribute, s_bQM_PageRolesOn || s_bQM_PageKitsWithoutRoles);
		QM_UpdateRadioRow(manager);
	}

	//------------------------------------------------------------------------------------------------
	//! The base kit radio row acts only while base kits act and their radio button is on
	static void QM_UpdateRadioRow(notnull SCR_AttributesManagerEditorComponent manager)
	{
		bool kitsAct = s_bQM_PageRolesOn || s_bQM_PageKitsWithoutRoles;
		QM_SettingsEditorAttributes.EnableKeys(manager, "setup." + QM_SetupEditorAttributes.KEY_RADIO, kitsAct && s_bQM_PageKitRadio);
	}

	//------------------------------------------------------------------------------------------------
	//! The base kit items row reports its radio button (QM_KitItemsEditorAttribute)
	static void QM_SetPageKitRadio(bool on)
	{
		s_bQM_PageKitRadio = on;
	}

	//! kits.radio as the open settings page shows it
	protected static bool s_bQM_PageKitRadio = true;

	//! roles.enabled and kits.withoutRoles as the open settings page shows them
	protected static bool s_bQM_PageRolesOn;

	//------------------------------------------------------------------------------------------------
	static bool QM_PageRolesOn()
	{
		return s_bQM_PageRolesOn;
	}
	protected static bool s_bQM_PageKitsWithoutRoles;
}

//! kits.withoutRoles: a switch of its own class, so roles.enabled can grey it out alone
//! (SCR_AttributesManagerEditorComponent.SetAttributeEnabled matches the exact class, :744)
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_KitsWithoutRolesEditorAttribute : QM_SettingToggleEditorAttribute
{
}

//! kits.map, kits.compass, kits.radio: three buttons, yellow on and grey off, as the vanilla arsenal types
//! (SCR_ArsenalEnabledTypesEditorAttribute: flags 1, 2, 4 as an int). Switching one on also switches the item on for
//! everyone in arsenal.json (QM_BaseKit.AllowKitItems).
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_KitItemsEditorAttribute : SCR_BaseMultiSelectPresetsEditorAttribute
{
	//! The settings page key for rights and the log; the file keys are kits.map, kits.compass and kits.radio
	static const string KEY = "kits.items";

	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		string text = QM_SettingsEditorAttributes.TextKey(KEY);
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(text + "_Name", text + "_Description");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor(KEY);

		if (m_Layout.IsEmpty())
			m_Layout = QM_SettingsEditorAttributes.LAYOUT_MULTI;

		m_bUseIcon = false;
		m_iButtonsOnRow = 3;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		super.ReadVariable(item, manager);
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, KEY))
			return null;

		return SCR_BaseEditorAttributeVar.CreateInt(QM_Config.Get().GetKitItemFlags());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, KEY))
			return;

		QM_Config config = QM_Config.Get();
		int before = config.GetKitItemFlags();
		int flags = var.GetInt() & (QM_Config.KIT_MAP | QM_Config.KIT_COMPASS | QM_Config.KIT_RADIO);
		if (flags == before)
			return;

		config.SetKitItemFlags(flags);
		QM_SettingsEditorAttributes.LogChange(playerID, KEY, string.Format("map %1, compass %2, radio %3", config.m_bKitsMap, config.m_bKitsCompass, config.m_bKitsRadio));

		// Newly on: also on for everyone in arsenal.json
		int switchedOn = flags & ~before;
		if (switchedOn != 0)
			QM_BaseKit.AllowKitItems(switchedOn, playerID);

		QM_ConfigReload.ScheduleApply_S();
	}

	//------------------------------------------------------------------------------------------------
	//! The radio button greys out the radio choice below (QM_SettingToggleEditorAttribute.QM_UpdateRadioRow)
	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		super.UpdateInterlinkedVariables(var, manager, isInit);
		if (!manager || !var)
			return;

		QM_SettingToggleEditorAttribute.QM_SetPageKitRadio((var.GetInt() & QM_Config.KIT_RADIO) != 0);
		QM_SettingToggleEditorAttribute.QM_UpdateRadioRow(manager);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();
		AddPreset("#QM_Setting_kits_map_Name", QM_Config.KIT_MAP);
		AddPreset("#QM_Setting_kits_compass_Name", QM_Config.KIT_COMPASS);
		AddPreset("#QM_Setting_kits_radio_Name", QM_Config.KIT_RADIO);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPreset(string name, int flag)
	{
		SCR_EditorAttributeFloatStringValueHolder holder = new SCR_EditorAttributeFloatStringValueHolder();
		holder.SetName(name);
		holder.SetFloatValue(flag);
		m_aValues.Insert(holder);
	}
}

//! arsenal.ifak (Ben, 18 December 2026): one button per medical item of the loaded mods, read again each time the page
//! opens (GetEntries calls CreatePresets, SCR_BaseMultiSelectPresetsEditorAttribute.c); on means roles with
//! medical_ifak (every role but the medic) may take it, the medic (medical_medic) takes every medical item. The
//! buttons map by index to QM_ArsenalBrowser.GetMedicalItems, the same list on server and client; the states travel
//! as the vanilla flag vector, 31 per component, at most 93 items (MAX_ITEMS). Saved in arsenal.json ("medicalIfak").
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_IfakItemsEditorAttribute : SCR_BaseMultiSelectPresetsEditorAttribute
{
	static const string KEY = "arsenal.ifak";
	//! The vanilla vector holds 3 x 31 states (SCR_BaseMultiSelectPresetsEditorAttribute.AddOrderedState)
	static const int MAX_ITEMS = 93;

	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		string text = QM_SettingsEditorAttributes.TextKey(KEY);
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(text + "_Name", text + "_Description");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor(KEY);

		if (m_Layout.IsEmpty())
			m_Layout = QM_SettingsEditorAttributes.LAYOUT_MULTI;

		m_bUseIcon = false;
		// One per row, the full width for "Name (Mod)": two per row cut the labels (Ben, 18 December 2026)
		m_iButtonsOnRow = 1;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetItems(notnull array<ResourceName> outPrefabs)
	{
		QM_ArsenalBrowser.GetMedicalItems(outPrefabs);
		if (outPrefabs.Count() > MAX_ITEMS)
			outPrefabs.Resize(MAX_ITEMS);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		super.ReadVariable(item, manager);
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, KEY))
			return null;

		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		if (prefabs.IsEmpty())
			return null;

		set<string> ifak = QM_ArsenalBrowser.Get().IfakOf();
		foreach (ResourceName prefab : prefabs)
			AddOrderedState(ifak.Contains(QM_LoadoutApplier.ToGuid(prefab)));

		return SCR_BaseEditorAttributeVar.CreateVector(GetFlagVector());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, KEY))
			return;

		super.WriteVariable(item, var, manager, playerID);
		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		// Items past MAX_ITEMS have no button: they keep their state
		set<string> ifak = new set<string>();
		foreach (string kept : QM_ArsenalBrowser.Get().IfakOf())
			ifak.Insert(kept);

		foreach (ResourceName prefab : prefabs)
		{
			string guid = QM_LoadoutApplier.ToGuid(prefab);
			if (GetOrderedState())
				ifak.Insert(guid);
			else
				ifak.RemoveItem(guid);
		}

		if (QM_ArsenalBrowser.Get().SetIfak_S(ifak, playerID))
			QM_Log.Info("Config", "QM_Config_Changed", string.Format("player %1 set %2 to %3 medical items", playerID, KEY, ifak.Count()));
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();
		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		// "Name (Mod)"; the same name twice in one mod (US and USSR saline) adds the factions, else the file name
		array<string> labels = {};
		map<string, int> seen = new map<string, int>();
		foreach (ResourceName prefab : prefabs)
		{
			string label = QM_ArsenalFilter.DisplayNameOf(prefab) + " (" + QM_ArsenalBrowser.ModTitle(QM_ArsenalBrowser.ModOf(prefab)) + ")";
			labels.Insert(label);
			seen.Set(label, seen.Get(label) + 1);
		}

		foreach (int i, ResourceName item : prefabs)
		{
			string name = labels[i];
			if (seen.Get(name) > 1)
			{
				string extra;
				QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(item);
				if (info)
				{
					foreach (string factionKey : info.m_aFactions)
					{
						if (!extra.IsEmpty())
							extra += "/";

						extra += factionKey;
					}
				}

				if (extra.IsEmpty())
					extra = FilePath.StripExtension(FilePath.StripPath(item));

				name = QM_ArsenalFilter.DisplayNameOf(item) + " (" + QM_ArsenalBrowser.ModTitle(QM_ArsenalBrowser.ModOf(item)) + ", " + extra + ")";
			}

			SCR_EditorAttributeFloatStringValueHolder holder = new SCR_EditorAttributeFloatStringValueHolder();
			holder.SetName(name);
			m_aValues.Insert(holder);
		}
	}
}

//! A quartermaster.json number: a slider (range and step from m_baseValues in QM_SettingsAttributes.conf)
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_SettingNumberEditorAttribute : SCR_BaseValueListEditorAttribute
{
	[Attribute(desc: "quartermaster.json key, for example locker.defaultCooldownSec")]
	protected string m_sQM_Key;

	//------------------------------------------------------------------------------------------------
	string QM_GetKey()
	{
		return m_sQM_Key;
	}


	//------------------------------------------------------------------------------------------------
	//! Global attributes may be listed more than once per class (SCR_BaseEditorAttribute.c:101-107); every QM
	//! setting uses one of three classes and names its key in the config
	override bool BoolAllowDuplicate()
	{
		return true;
	}
	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		string text = QM_SettingsEditorAttributes.TextKey(m_sQM_Key);
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(text + "_Name", text + "_Description");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor(m_sQM_Key);

		if (m_Layout.IsEmpty())
			m_Layout = QM_SettingsEditorAttributes.LAYOUT_SLIDER;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(QM_Config.Get().GetSettingInt(m_sQM_Key));
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, m_sQM_Key))
			return;

		int value = Math.Round(var.GetFloat());
		QM_Config config = QM_Config.Get();
		if (config.GetSettingInt(m_sQM_Key) == value || !config.SetSettingInt(m_sQM_Key, value))
			return;

		QM_SettingsEditorAttributes.LogChange(playerID, m_sQM_Key, value.ToString());
		QM_ConfigReload.ScheduleApply_S();
	}
}
