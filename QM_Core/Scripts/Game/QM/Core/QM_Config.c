//! Server settings from $profile:Quartermaster/quartermaster.json (design: Configuration).
//! A missing file is written with the defaults; a missing key keeps its default; an invalid value is logged and ignored.
//! The settings are described once in QM_SettingDefs (key, type, default, choices, range); reading, checking,
//! writing, the log line and the page's choices follow from it. A new setting: one line there, its field and one line
//! in ApplyFields, plus the page attribute and its strings.
class QM_Config
{
	protected static ref QM_Config s_Instance;

	protected static const int VERSION = 1;

	//! Every table setting (QM_SettingDefs) by key, as text: the source of Save and of the fields below
	protected ref map<string, string> m_mValues = new map<string, string>();

	//! auto or free in 1.9.0 (conflict, supplies and fixed from M6)
	string m_sCostMode = "auto";

	//! Wait time between two loadouts per player, in seconds
	int m_iLockerCooldownSec = 60;

	//! Loadouts offered per locker (Ben, 19 December 2026: 20 by default, at most LOCKER_SLOTS_MAX); the action menu
	//! shows at most LOCKER_ACTIONS of them (the slot actions of QM_Locker.et), the locker menu (locker.menu) all
	int m_iLockerSlots = 20;
	static const int LOCKER_SLOTS_MAX = 50;
	static const int LOCKER_ACTIONS = 12;

	//! Which locker loadouts a player sees: "role" (own role and open loadouts) or "all" (every loadout of the faction)
	string m_sLockerShowLoadouts = "role";

	//! Players without a QM role see every loadout of their faction
	bool m_bLockerRolelessSeeAll = true;

	//! Taking a loadout of another role also gives the player that role (limits and role lock apply)
	bool m_bLockerTakeAssignsRole = false;

	//! Locker menu with an item list preview (M6); off: the take actions in the action menu only
	bool m_bLockerMenu = false;

	//! Face choice in the locker menu ("< Face x/y >"); off: the row is hidden and stored faces are not applied after
	//! a respawn (faces.json stays, so switching it on again brings them back)
	bool m_bLockerFaceChoice = true;

	//! Strict apply (stage 2, Ben 11 December 2026): a loadout goes on completely or not at all, as before. Off (the
	//! default): what cannot be put on (mod not loaded, no room) is skipped and named, the rest is applied.
	bool m_bLockerStrictApply = false;

	//! Who may capture loadouts: admin, gm, both, or everyone (test servers only)
	string m_sCaptureAllowed = "both";

	//! gm.rights: "all", "none", or the functions a Game Master may use (GM_EDIT_LOCKER, ...)
	ref array<string> m_aGmRights = {GM_ALL};

	//! gm.settingsAccess (Ben, 9 December 2026): who sees the QM pages and the Quartermaster toolbar dialog in the
	//! editor: admin (logged-in server admins), both (admins and Game Masters with gm.rights "settings"), none (file only)
	string m_sGmSettingsAccess = SETTINGS_ADMIN;
	static const string SETTINGS_ADMIN = "admin";
	static const string SETTINGS_BOTH = "both";
	static const string SETTINGS_NONE = "none";

	static const string GM_ALL = "all";
	static const string GM_NONE = "none";
	static const string GM_EDIT_LOCKER = "editLocker";
	static const string GM_CHANGE_ROLE = "changeRole";
	//! The QM page in the Game Master's game settings and the Quartermaster toolbar button (1.9.1)
	static const string GM_SETTINGS = "settings";

	//! Role limits (roles.json "limit"): none, group or faction
	string m_sRoleLimitScope = "none";

	//! After the first spawn in a role the player keeps it until the server restarts
	bool m_bRoleLockAfterFirstChoice = true;

	//! roles.enabled (1.9.6, Ben, 10 December 2026): off = no QM roles. The deploy menu shows the scenario's vanilla
	//! roles, players spawn with vanilla gear and no base kit, the arsenal lets everyone take everything but the
	//! items switched off for everyone, and the locker offers every loadout of the faction without assigning a role.
	bool m_bRolesEnabled = true;

	//! Entity names of the spawn points for respawns (entry ending in *: prefix); empty: every vanilla point
	ref array<string> m_aSpawnRespawnPoints = {};

	//! Entity names of the spawn points for the first spawn since the server start; empty: the respawn list
	ref array<string> m_aSpawnJoinPoints = {};

	//! Radio backpack spawns: QM_SpawnRules.RADIO_OFF, RADIO_GROUP or RADIO_FACTION
	int m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_GROUP;

	//! After an applied base kit or loadout and after a group change, tune the radio to the group frequencies again
	bool m_bRadioRetuneAfterLoadout = true;

	//! Base kit without roles (next feature release, design: "Base kit without roles"): with roles.enabled off, a spawn
	//! gets the automatic base kit and the all-roles baseKitItems. No effect while roles are on.
	bool m_bKitsWithoutRoles = true;

	//! What the automatic base kit keeps besides the clothing: the map, the compass and the radio the soldier spawned
	//! with (a radio from baseKitItems replaces the spawned one). Off: removed like the rest.
	bool m_bKitsMap = true;
	bool m_bKitsCompass = true;
	bool m_bKitsRadio = true;

	//! Uniform override (Ben, 11 December 2026): on, every spawn of a faction with a chosen set, with or without a QM
	//! role, comes as that set's soldier (QM_Camo). Off: the scenario's and the roles' own soldiers.
	bool m_bCamoOverride;

	//! Chosen sets, one "FACTION=value" each; value as in QM_SetupEditorAttributes.GetCamoChoices ("folder" of the
	//! faction itself, "OTHER|folder" of another faction). Kept while the override is off.
	ref array<string> m_aCamoSets = {};

	//! Flags of the settings page button box (QM_KitItemsEditorAttribute)
	static const int KIT_MAP = 1;
	static const int KIT_COMPASS = 2;
	static const int KIT_RADIO = 4;

	//! ui.playerListRoles: role icons in the player list for the own faction (faction), everyone (all) or off
	string m_sUiPlayerListRoles = PLAYER_LIST_FACTION;

	static const string PLAYER_LIST_OFF = "off";
	static const string PLAYER_LIST_FACTION = "faction";
	static const string PLAYER_LIST_ALL = "all";

	//! Inventory guard (M4): remove disallowed items (GUARD_REMOVE), only log them (GUARD_LOG) or off (GUARD_OFF)
	string m_sArsenalGuard = GUARD_REMOVE;

	//! The guard also checks items picked up from the ground, the dead and vehicles; off: only newly spawned items
	bool m_bArsenalGuardPickups = false;

	//! Medical kits (the medic bag, a heal station players carry) may be taken from arsenals; false takes them out for
	//! everyone but the Game Master, whatever the role profiles say
	bool m_bArsenalMedicalKits = true;
	//! arsenal.compatBonItems: the animation items of BON Action Animations pass every rule (default on)
	bool m_bArsenalCompatBonItems = true;
	//! arsenal.preserveRoleOverrides: a switch for everyone leaves the roles' own rules for the item alone (default off)
	bool m_bArsenalPreserveRoleOverrides;

	//! deploy.roleOnMap (design: Role on the map): the role is picked on the map only; joining a faction gives the
	//! player its first free role so the first menu can continue
	//! On by default since 1.9.1 (Ben, 10 December 2026): one role choice instead of two confuses players less
	bool m_bDeployRoleOnMap = true;

	//! arsenal.sidearmForAll (Ben, 9 December 2026): every whitelist profile may take pistols, as if each listed
	//! secondary: pistol (QM_RuleStore.Load adds the group)
	bool m_bArsenalSidearmForAll;

	//! arsenal.gmSeesAll (Ben, 10 December 2026): a Game Master sees and takes every item; off (default) the Game
	//! Master's role rules apply as for every player, in crates, other arsenal menus and the inventory guard
	bool m_bArsenalGmSeesAll;

	//! Items of a hostile faction (only in a hostile faction's arsenal catalog, not in the player's own):
	//! weapons and their ammo, and uniforms, vests and helmets. ENEMY_ALLOW or ENEMY_BLOCK; weapons also ENEMY_PICKUP.
	string m_sArsenalEnemyWeapons = ENEMY_ALLOW;
	string m_sArsenalEnemyClothing = ENEMY_ALLOW;

	//! arsenal.ammo (Ben, 18 December 2026): which ammo a player with a role profile may take beyond the categories
	//! the profile releases. AMMO_ROLE: for the weapons of the own profile (the profile's derived ammo);
	//! AMMO_CARRIED: also for every weapon the player carries, picked up ones and their attachments included;
	//! AMMO_FACTION: also for every weapon any role of the player's faction may take; AMMO_ALL: every ammo of every
	//! faction, enemy ammo included. A deny on the ammo always wins.
	string m_sArsenalAmmo = AMMO_FACTION;

	static const string AMMO_ROLE = "role";
	static const string AMMO_CARRIED = "carried";
	static const string AMMO_FACTION = "faction";
	static const string AMMO_ALL = "all";

	static const string ENEMY_ALLOW = "allow";
	static const string ENEMY_BLOCK = "block";
	//! arsenal.enemyWeapons only: not from the arsenal, but picked up from the ground, the dead and vehicles (Ben,
	//! 18 December 2026: players may use enemy weapons and their ammo when their own run short)
	static const string ENEMY_PICKUP = "pickup";

	static const string GUARD_REMOVE = "remove";
	static const string GUARD_LOG = "log";
	static const string GUARD_OFF = "off";

	//! Source of truth per subsystem (sources.*): "qm" or the ID of a registered provider
	string m_sSourceRoles = QM_SourceRegistry.OWN;
	string m_sSourceKits = QM_SourceRegistry.OWN;
	string m_sSourceItemRules = QM_SourceRegistry.OWN;
	//! sources.groups: "vanilla" (the game mode or a group mod) or a registered provider such as "muster"
	string m_sSourceGroups = QM_SourceRegistry.VANILLA;

	//! sources.itemRuleFallback: what applies if the configured item rule source is not registered
	static const string ITEM_RULE_FALLBACK_LOCK_ALL = "lockAll";
	static const string ITEM_RULE_FALLBACK_QM = "qm";
	static const string ITEM_RULE_FALLBACK_UNFILTERED = "unfiltered";
	string m_sItemRuleFallback = ITEM_RULE_FALLBACK_LOCK_ALL;

	//------------------------------------------------------------------------------------------------
	//! Loadouts a locker offers: locker.slots, with the action menu (locker.menu off) at most LOCKER_ACTIONS
	int GetOfferMax()
	{
		if (m_bLockerMenu)
			return m_iLockerSlots;

		return Math.Min(m_iLockerSlots, LOCKER_ACTIONS);
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
	static QM_Config Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_Config();
			s_Instance.Load();
		}

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: reads the file again into a new instance (design: Reload the QM files at runtime). The new state
	//! replaces the old one only if the file loaded; a file that does not parse keeps the old state.
	//! \return false if the file was refused
	static bool ReloadFile()
	{
		QM_Config loaded = new QM_Config();
		if (!loaded.Load())
			return false;

		s_Instance = loaded;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Load()
	{
		ResetToDefaults();
		string path = QM_Paths.CONFIG;
		if (!FileIO.FileExists(path))
		{
			if (!FileIO.FileExists(QM_Paths.CONFIG_OLD))
			{
				if (Save())
					QM_Log.Info("Config", "QM_Config_Created", QM_Paths.CONFIG);

				return true;
			}

			// A server set up with a test build before 1.9.0 keeps working until the admin renames the file
			path = QM_Paths.CONFIG_OLD;
			QM_Log.Warn("Config", "QM_Config_OldName", "reading Quartermaster/config.json: rename it to quartermaster.json, the old name is read only while quartermaster.json is missing");
		}

		// JsonLoadContext skips missing objects by default (LoadContainerContext.c:18-23): StartObject succeeds for a
		// section that is not in the file and the EndObject after it leaves the wrong level. Optional sections are
		// therefore checked with DoesObjectExist (LoadContext.c:37) first.
		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(path))
		{
			QM_Log.Error("Config", "QM_Config_Invalid", string.Format("%1 is not valid JSON, defaults are used", FilePath.StripPath(path)));
			return false;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Config", "QM_Config_Invalid", string.Format("%1 version %2 is newer than this QM version (%3), defaults are used", FilePath.StripPath(path), version, VERSION));
			return false;
		}

		array<string> sections = {};
		QM_SettingDefs.GetSections(sections);
		array<QM_SettingDef> defs = {};
		foreach (string section : sections)
		{
			if (!context.DoesObjectExist(section) || !context.StartObject(section))
				continue;

			QM_SettingDefs.GetSection(section, defs);
			foreach (QM_SettingDef def : defs)
			{
				ReadSetting(context, def);
			}

			ReadSpecial(context, section);
			context.EndObject();
		}

		ApplyFields();
		QM_Log.Info("Config", "QM_Config_Loaded", Summary());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Every table setting back to its default, the lists empty
	protected void ResetToDefaults()
	{
		m_mValues.Clear();
		array<QM_SettingDef> defs = {};
		QM_SettingDefs.GetAll(defs);
		foreach (QM_SettingDef def : defs)
		{
			m_mValues.Set(def.m_sKey, def.m_sDefault);
		}

		m_aGmRights = {GM_ALL};
		m_aSpawnRespawnPoints.Clear();
		m_aSpawnJoinPoints.Clear();
		m_aCamoSets.Clear();
		ApplyFields();
	}

	//------------------------------------------------------------------------------------------------
	//! Reads one table setting from the open section; a missing key keeps the default, an invalid value is logged
	protected void ReadSetting(notnull JsonLoadContext context, notnull QM_SettingDef def)
	{
		string current = m_mValues.Get(def.m_sKey);
		if (def.m_iType == QM_SettingDef.TYPE_BOOL)
		{
			bool flag;
			if (context.ReadValue(def.m_sName, flag))
				m_mValues.Set(def.m_sKey, QM_SettingDef.BoolText(flag));

			return;
		}

		if (def.m_iType == QM_SettingDef.TYPE_INT)
		{
			int number;
			if (context.ReadValue(def.m_sName, number))
				m_mValues.Set(def.m_sKey, def.Clamp(number).ToString());

			return;
		}

		string text;
		if (!context.ReadValue(def.m_sName, text) || text.IsEmpty())
			return;

		if (def.m_iType == QM_SettingDef.TYPE_TEXT)
		{
			m_mValues.Set(def.m_sKey, text);
			return;
		}

		string choice = def.Canonical(text);
		if (!choice.IsEmpty())
			m_mValues.Set(def.m_sKey, choice);
		else
			QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("%1 '%2' is unknown (%3), using '%4'", def.m_sKey, text, def.ChoiceList(), current));
	}

	//------------------------------------------------------------------------------------------------
	//! The values the table cannot describe: lists
	protected void ReadSpecial(notnull JsonLoadContext context, string section)
	{
		switch (section)
		{
			case "gm":
			{
				// A string ("all", "none", one function) or a list of functions
				array<string> rights = {};
				string text;
				if (context.ReadValue("rights", text) && !text.IsEmpty())
					rights.Insert(text);
				else
					ReadNames(context, "rights", rights);

				if (!rights.IsEmpty())
					m_aGmRights = rights;

				break;
			}
			case "spawn":
			{
				ReadNames(context, "respawnPoints", m_aSpawnRespawnPoints);
				ReadNames(context, "joinPoints", m_aSpawnJoinPoints);
				break;
			}
			case "camo":
			{
				ReadNames(context, "sets", m_aCamoSets);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Copies the table values into the fields the rest of QM reads. The fields are a read-only mirror: change a
	//! setting with SetSettingText/Bool/Int, which keep both in step, or Save writes the old value.
	protected void ApplyFields()
	{
		m_sCostMode = Text("cost.mode");
		m_iLockerCooldownSec = Number("locker.defaultCooldownSec");
		m_iLockerSlots = Number("locker.slots");
		m_sLockerShowLoadouts = Text("locker.showLoadouts");
		m_bLockerRolelessSeeAll = Flag("locker.rolelessSeeAll");
		m_bLockerTakeAssignsRole = Flag("locker.takeAssignsRole");
		m_bLockerMenu = Flag("locker.menu");
		m_bLockerFaceChoice = Flag("locker.faceChoice");
		m_bLockerStrictApply = Flag("locker.strictApply");
		m_sCaptureAllowed = Text("capture.allowed");
		m_sGmSettingsAccess = Text("gm.settingsAccess");
		m_bRolesEnabled = Flag("roles.enabled");
		m_sRoleLimitScope = Text("roles.limitScope");
		m_bRoleLockAfterFirstChoice = Flag("roles.lockAfterFirstChoice");
		m_iSpawnRadioBackpack = QM_SpawnRules.RadioModeOf(Text("spawn.radioBackpack"));
		m_sSourceRoles = Text("sources.roles");
		m_sSourceKits = Text("sources.kits");
		m_sSourceItemRules = Text("sources.itemRules");
		m_sSourceGroups = Text("sources.groups");
		m_sItemRuleFallback = Text("sources.itemRuleFallback");
		m_bKitsWithoutRoles = Flag("kits.withoutRoles");
		m_bKitsMap = Flag("kits.map");
		m_bKitsCompass = Flag("kits.compass");
		m_bKitsRadio = Flag("kits.radio");
		m_bCamoOverride = Flag("camo.override");
		m_bRadioRetuneAfterLoadout = Flag("radio.retuneAfterLoadout");
		m_sUiPlayerListRoles = Text("ui.playerListRoles");
		m_bDeployRoleOnMap = Flag("deploy.roleOnMap");
		m_sArsenalGuard = Text("arsenal.guard");
		m_sArsenalAmmo = Text("arsenal.ammo");
		m_bArsenalGuardPickups = Flag("arsenal.guardPickups");
		m_bArsenalMedicalKits = Flag("arsenal.medicalKits");
		m_bArsenalCompatBonItems = Flag("arsenal.compatBonItems");
		m_bArsenalPreserveRoleOverrides = Flag("arsenal.preserveRoleOverrides");
		m_bArsenalSidearmForAll = Flag("arsenal.sidearmForAll");
		m_bArsenalGmSeesAll = Flag("arsenal.gmSeesAll");
		m_sArsenalEnemyWeapons = Text("arsenal.enemyWeapons");
		m_sArsenalEnemyClothing = Text("arsenal.enemyClothing");
	}

	//------------------------------------------------------------------------------------------------
	protected string Text(string key)
	{
		return m_mValues.Get(key);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Flag(string key)
	{
		return m_mValues.Get(key) == QM_SettingDef.TRUE_TEXT;
	}

	//------------------------------------------------------------------------------------------------
	protected int Number(string key)
	{
		return m_mValues.Get(key).ToInt();
	}

	//------------------------------------------------------------------------------------------------
	//! "key=value" for every table setting, then the lists. Short pieces joined with + (CLAUDE.md rule 11).
	string Summary()
	{
		string summary;
		array<QM_SettingDef> defs = {};
		QM_SettingDefs.GetAll(defs);
		foreach (QM_SettingDef def : defs)
		{
			if (!summary.IsEmpty())
				summary += ", ";

			summary += def.m_sKey + "=" + m_mValues.Get(def.m_sKey);
		}

		summary += ", gm.rights=" + JoinRights() + ", spawn: " + m_aSpawnRespawnPoints.Count().ToString() + " respawn / " + m_aSpawnJoinPoints.Count().ToString() + " join points, camo.sets=" + m_aCamoSets.Count().ToString();
		return summary;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the chosen uniform set of the faction (camo.sets), also while the override is off; empty: none
	string GetCamoSet(string factionKey)
	{
		string prefix = factionKey + "=";
		foreach (string line : m_aCamoSets)
		{
			if (line.StartsWith(prefix))
				return line.Substring(prefix.Length(), line.Length() - prefix.Length());
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Sets or (empty value) clears the faction's uniform set
	void SetCamoSet(string factionKey, string value)
	{
		string prefix = factionKey + "=";
		for (int i = m_aCamoSets.Count() - 1; i >= 0; i--)
		{
			if (m_aCamoSets[i].StartsWith(prefix))
				m_aCamoSets.Remove(i);
		}

		if (!value.IsEmpty())
			m_aCamoSets.Insert(prefix + value);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: writes the current values to quartermaster.json ("Save and close" on the settings page). The previous file is kept as
	//! quartermaster.json.bak (FileIO.CopyFile, as SCR_FileIOHelper.c:226).
	bool SaveWithBackup()
	{
		string backup = QM_Paths.CONFIG + ".bak";
		if (FileIO.FileExists(QM_Paths.CONFIG))
		{
			FileIO.DeleteFile(backup);
			FileIO.CopyFile(QM_Paths.CONFIG, backup);
		}

		return Save();
	}

	//------------------------------------------------------------------------------------------------
	//! The settings the Game Master page shows (QM_SettingsEditorAttributes), read by their JSON key
	string GetSettingText(string key)
	{
		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType == QM_SettingDef.TYPE_BOOL || def.m_iType == QM_SettingDef.TYPE_INT)
			return string.Empty;

		return m_mValues.Get(key);
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a text setting or the value is not one of its choices
	bool SetSettingText(string key, string value)
	{
		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType == QM_SettingDef.TYPE_BOOL || def.m_iType == QM_SettingDef.TYPE_INT)
			return false;

		if (def.m_iType == QM_SettingDef.TYPE_CHOICE)
		{
			value = def.Canonical(value);
			if (value.IsEmpty())
				return false;
		}

		m_mValues.Set(key, value);
		ApplyFields();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool GetSettingBool(string key)
	{
		switch (key)
		{
			case "gm.rights.editLocker": return HasGmRight(GM_EDIT_LOCKER);
			case "gm.rights.changeRole": return HasGmRight(GM_CHANGE_ROLE);
			case "gm.rights.settings": return HasGmRight(GM_SETTINGS);
		}

		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType != QM_SettingDef.TYPE_BOOL)
			return false;

		return Flag(key);
	}

	//------------------------------------------------------------------------------------------------
	//! kits.map, kits.compass and kits.radio as flags (KIT_MAP, KIT_COMPASS, KIT_RADIO)
	int GetKitItemFlags()
	{
		int flags;
		if (m_bKitsMap)
			flags |= KIT_MAP;

		if (m_bKitsCompass)
			flags |= KIT_COMPASS;

		if (m_bKitsRadio)
			flags |= KIT_RADIO;

		return flags;
	}

	//------------------------------------------------------------------------------------------------
	void SetKitItemFlags(int flags)
	{
		SetSettingBool("kits.map", (flags & KIT_MAP) != 0);
		SetSettingBool("kits.compass", (flags & KIT_COMPASS) != 0);
		SetSettingBool("kits.radio", (flags & KIT_RADIO) != 0);
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a switch
	bool SetSettingBool(string key, bool value)
	{
		switch (key)
		{
			case "gm.rights.editLocker": SetGmRight(GM_EDIT_LOCKER, value); return true;
			case "gm.rights.changeRole": SetGmRight(GM_CHANGE_ROLE, value); return true;
			case "gm.rights.settings": SetGmRight(GM_SETTINGS, value); return true;
		}

		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType != QM_SettingDef.TYPE_BOOL)
			return false;

		m_mValues.Set(key, QM_SettingDef.BoolText(value));
		ApplyFields();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	int GetSettingInt(string key)
	{
		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType != QM_SettingDef.TYPE_INT)
			return 0;

		return Number(key);
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a number setting; the value is clamped to the setting's range
	bool SetSettingInt(string key, int value)
	{
		QM_SettingDef def = QM_SettingDefs.Find(key);
		if (!def || def.m_iType != QM_SettingDef.TYPE_INT)
			return false;

		m_mValues.Set(key, def.Clamp(value).ToString());
		ApplyFields();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: may this player see and change the QM settings in the editor (gm.settingsAccess)?
	//! Admin: QM_RuleEngine.IsServerAdmin (voted admins do not count). Game Master: an unlimited editor, which vanilla marks with the role
	//! GAME_MASTER (SCR_EditorManagerEntity.c:593-600); tools that grant Game Master without admin (Server Admin
	//! Manager and role mods) end up here as well. Game Masters also need gm.rights "settings".
	bool MayUseSettings(int playerId)
	{
		if (m_sGmSettingsAccess == SETTINGS_NONE)
			return false;

		if (QM_RuleEngine.IsServerAdmin(playerId))
			return true;

		return m_sGmSettingsAccess == SETTINGS_BOTH && QM_RuleEngine.IsGameMaster(playerId) && HasGmRight(GM_SETTINGS);
	}

	//------------------------------------------------------------------------------------------------
	//! gm.rights: may a Game Master use this function?
	bool HasGmRight(string function)
	{
		if (m_aGmRights.Contains(GM_NONE))
			return false;

		return m_aGmRights.Contains(GM_ALL) || m_aGmRights.Contains(function);
	}

	//------------------------------------------------------------------------------------------------
	//! gm.rights from the settings page: one switch per function; all three on is "all", none on is "none"
	protected void SetGmRight(string function, bool allowed)
	{
		array<string> functions = {GM_EDIT_LOCKER, GM_CHANGE_ROLE, GM_SETTINGS};
		array<string> rights = {};
		foreach (string each : functions)
		{
			bool has = HasGmRight(each);
			if (each == function)
				has = allowed;

			if (has)
				rights.Insert(each);
		}

		if (rights.Count() == functions.Count())
			m_aGmRights = {GM_ALL};
		else if (rights.IsEmpty())
			m_aGmRights = {GM_NONE};
		else
			m_aGmRights = rights;
	}

	//------------------------------------------------------------------------------------------------
	protected string JoinRights()
	{
		return QM_Str.Join(m_aGmRights, ",");
	}

	//------------------------------------------------------------------------------------------------
	//! Reads a list of entity names; blanks and empty entries are dropped. A missing key keeps the default.
	protected static void ReadNames(notnull JsonLoadContext context, string key, notnull array<string> target)
	{
		array<string> names = {};
		if (!context.ReadValue(key, names) || !names)
			return;

		target.Clear();
		foreach (string name : names)
		{
			name.TrimInPlace();
			if (!name.IsEmpty())
				target.Insert(name);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Save()
	{
		if (!QM_Paths.EnsureDirectory())
		{
			QM_Log.Error("Config", "QM_Config_Invalid", "cannot create " + QM_Paths.DIRECTORY);
			return false;
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);

		array<string> sections = {};
		QM_SettingDefs.GetSections(sections);
		array<QM_SettingDef> defs = {};
		foreach (string section : sections)
		{
			context.StartObject(section);
			QM_SettingDefs.GetSection(section, defs);
			foreach (QM_SettingDef def : defs)
			{
				string value = m_mValues.Get(def.m_sKey);
				// Typed locals: an expression passed straight to WriteValue is written as a number (1/0), which
				// ReadValue into a bool then refuses (self-test 22 December 2026)
				if (def.m_iType == QM_SettingDef.TYPE_BOOL)
				{
					bool flag = value == QM_SettingDef.TRUE_TEXT;
					context.WriteValue(def.m_sName, flag);
				}
				else if (def.m_iType == QM_SettingDef.TYPE_INT)
				{
					int number = value.ToInt();
					context.WriteValue(def.m_sName, number);
				}
				else
					context.WriteValue(def.m_sName, value);
			}

			WriteSpecial(context, section);
			context.EndObject();
		}

		return context.SaveToFile(QM_Paths.CONFIG);
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteSpecial(notnull PrettyJsonSaveContext context, string section)
	{
		switch (section)
		{
			case "gm":
			{
				if (m_aGmRights.Count() == 1)
					context.WriteValue("rights", m_aGmRights[0]);
				else
					context.WriteValue("rights", m_aGmRights);

				break;
			}
			case "spawn":
			{
				context.WriteValue("respawnPoints", m_aSpawnRespawnPoints);
				context.WriteValue("joinPoints", m_aSpawnJoinPoints);
				break;
			}
			case "camo":
			{
				context.WriteValue("sets", m_aCamoSets);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the configured provider ID of a subsystem (QM_SourceRegistry.SUBSYSTEM_*)
	string GetSource(string subsystem)
	{
		if (subsystem == QM_SourceRegistry.SUBSYSTEM_ROLES)
			return m_sSourceRoles;

		if (subsystem == QM_SourceRegistry.SUBSYSTEM_KITS)
			return m_sSourceKits;

		if (subsystem == QM_SourceRegistry.SUBSYSTEM_ITEM_RULES)
			return m_sSourceItemRules;

		if (subsystem == QM_SourceRegistry.SUBSYSTEM_GROUPS)
			return m_sSourceGroups;

		return QM_SourceRegistry.OwnId(subsystem);
	}
}
