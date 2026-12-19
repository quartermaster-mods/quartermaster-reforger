//! Server settings from $profile:Quartermaster/quartermaster.json (design: Configuration).
//! A missing file is written with the defaults; a missing key keeps its default; an invalid value is logged and ignored.
//! M2 reads the locker, cost and capture keys; later milestones add the rest of the table.
class QM_Config
{
	protected static ref QM_Config s_Instance;

	protected static const int VERSION = 1;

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

		string text;
		int number;

		if (context.DoesObjectExist("cost") && context.StartObject("cost"))
		{
			if (context.ReadValue("mode", text))
			{
				text.ToLower();
				if (QM_CostService.IsKnownMode(text))
					m_sCostMode = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("cost.mode '%1' is unknown (auto, free, conflict, supplies, fixed), using '%2'", text, m_sCostMode));
			}

			context.EndObject();
		}

		if (context.DoesObjectExist("locker") && context.StartObject("locker"))
		{
			if (context.ReadValue("defaultCooldownSec", number))
				m_iLockerCooldownSec = Math.Max(0, number);

			if (context.ReadValue("slots", number))
				m_iLockerSlots = Math.ClampInt(number, 1, LOCKER_SLOTS_MAX);

			if (context.ReadValue("showLoadouts", text))
			{
				text.ToLower();
				if (text == "role" || text == "all")
					m_sLockerShowLoadouts = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("locker.showLoadouts '%1' must be role or all, using '%2'", text, m_sLockerShowLoadouts));
			}

			bool lockerFlag;
			if (context.ReadValue("rolelessSeeAll", lockerFlag))
				m_bLockerRolelessSeeAll = lockerFlag;

			if (context.ReadValue("takeAssignsRole", lockerFlag))
				m_bLockerTakeAssignsRole = lockerFlag;

			if (context.ReadValue("menu", lockerFlag))
				m_bLockerMenu = lockerFlag;

			if (context.ReadValue("faceChoice", lockerFlag))
				m_bLockerFaceChoice = lockerFlag;

			if (context.ReadValue("strictApply", lockerFlag))
				m_bLockerStrictApply = lockerFlag;

			context.EndObject();
		}

		if (context.DoesObjectExist("capture") && context.StartObject("capture"))
		{
			if (context.ReadValue("allowed", text))
			{
				text.ToLower();
				if (text == "admin" || text == "gm" || text == "both" || text == "everyone")
					m_sCaptureAllowed = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("capture.allowed '%1' is unknown, using '%2'", text, m_sCaptureAllowed));
			}

			context.EndObject();
		}

		if (context.DoesObjectExist("gm") && context.StartObject("gm"))
		{
			// A string ("all", "none", one function) or a list of functions
			array<string> rights = {};
			if (context.ReadValue("rights", text) && !text.IsEmpty())
				rights.Insert(text);
			else
				ReadNames(context, "rights", rights);

			if (!rights.IsEmpty())
				m_aGmRights = rights;

			if (context.ReadValue("settingsAccess", text))
			{
				text.ToLower();
				if (text == SETTINGS_ADMIN || text == SETTINGS_BOTH || text == SETTINGS_NONE)
					m_sGmSettingsAccess = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("gm.settingsAccess '%1' is unknown, using '%2'", text, m_sGmSettingsAccess));
			}

			context.EndObject();
		}

		if (context.DoesObjectExist("roles") && context.StartObject("roles"))
		{
			if (context.ReadValue("limitScope", text))
			{
				text.ToLower();
				if (text == "none" || text == "group" || text == "faction")
					m_sRoleLimitScope = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("roles.limitScope '%1' is unknown, using '%2'", text, m_sRoleLimitScope));
			}

			bool flag;
			if (context.ReadValue("lockAfterFirstChoice", flag))
				m_bRoleLockAfterFirstChoice = flag;

			bool enabled;
			if (context.ReadValue("enabled", enabled))
				m_bRolesEnabled = enabled;

			context.EndObject();
		}

		if (context.DoesObjectExist("spawn") && context.StartObject("spawn"))
		{
			ReadNames(context, "respawnPoints", m_aSpawnRespawnPoints);
			ReadNames(context, "joinPoints", m_aSpawnJoinPoints);

			if (context.ReadValue("radioBackpack", text))
			{
				text.ToLower();
				if (text == "off")
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_OFF;
				else if (text == "group")
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_GROUP;
				else if (text == "faction")
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_FACTION;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("spawn.radioBackpack '%1' is unknown, using '%2'", text, QM_SpawnRules.RadioModeName(m_iSpawnRadioBackpack)));
			}

			context.EndObject();
		}

		if (context.DoesObjectExist("sources") && context.StartObject("sources"))
		{
			if (context.ReadValue("roles", text) && !text.IsEmpty())
				m_sSourceRoles = text;

			if (context.ReadValue("kits", text) && !text.IsEmpty())
				m_sSourceKits = text;

			if (context.ReadValue("itemRules", text) && !text.IsEmpty())
				m_sSourceItemRules = text;

			if (context.ReadValue("itemRuleFallback", text) && !text.IsEmpty())
			{
				if (text == ITEM_RULE_FALLBACK_LOCK_ALL || text == ITEM_RULE_FALLBACK_QM || text == ITEM_RULE_FALLBACK_UNFILTERED)
					m_sItemRuleFallback = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("sources.itemRuleFallback '%1' is unknown, using '%2'", text, m_sItemRuleFallback));
			}

			context.EndObject();
		}

		if (context.DoesObjectExist("arsenal") && context.StartObject("arsenal"))
		{
			if (context.ReadValue("guard", text) && !text.IsEmpty())
			{
				text.ToLower();
				if (text == GUARD_REMOVE || text == GUARD_LOG || text == GUARD_OFF)
					m_sArsenalGuard = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("arsenal.guard '%1' is unknown, using '%2'", text, m_sArsenalGuard));
			}

			if (context.ReadValue("ammo", text) && !text.IsEmpty())
			{
				text.ToLower();
				if (text == AMMO_ROLE || text == AMMO_CARRIED || text == AMMO_FACTION || text == AMMO_ALL)
					m_sArsenalAmmo = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("arsenal.ammo '%1' is unknown, using '%2'", text, m_sArsenalAmmo));
			}

			bool pickups;
			if (context.ReadValue("guardPickups", pickups))
				m_bArsenalGuardPickups = pickups;

			bool medicalKits;
			if (context.ReadValue("medicalKits", medicalKits))
				m_bArsenalMedicalKits = medicalKits;

			bool preserve;
			if (context.ReadValue("preserveRoleOverrides", preserve))
				m_bArsenalPreserveRoleOverrides = preserve;

			bool bonItems;
			if (context.ReadValue("compatBonItems", bonItems))
				m_bArsenalCompatBonItems = bonItems;

			bool sidearmForAll;
			if (context.ReadValue("sidearmForAll", sidearmForAll))
				m_bArsenalSidearmForAll = sidearmForAll;

			bool gmSeesAll;
			if (context.ReadValue("gmSeesAll", gmSeesAll))
				m_bArsenalGmSeesAll = gmSeesAll;

			m_sArsenalEnemyWeapons = ReadEnemySwitch(context, "enemyWeapons", m_sArsenalEnemyWeapons, true);
			m_sArsenalEnemyClothing = ReadEnemySwitch(context, "enemyClothing", m_sArsenalEnemyClothing, false);

			context.EndObject();
		}

		if (context.DoesObjectExist("kits") && context.StartObject("kits"))
		{
			bool kitFlag;
			if (context.ReadValue("withoutRoles", kitFlag))
				m_bKitsWithoutRoles = kitFlag;

			if (context.ReadValue("map", kitFlag))
				m_bKitsMap = kitFlag;

			if (context.ReadValue("compass", kitFlag))
				m_bKitsCompass = kitFlag;

			if (context.ReadValue("radio", kitFlag))
				m_bKitsRadio = kitFlag;

			context.EndObject();
		}

		if (context.DoesObjectExist("camo") && context.StartObject("camo"))
		{
			bool camoOverride;
			if (context.ReadValue("override", camoOverride))
				m_bCamoOverride = camoOverride;

			ReadNames(context, "sets", m_aCamoSets);
			context.EndObject();
		}

		if (context.DoesObjectExist("radio") && context.StartObject("radio"))
		{
			bool retune;
			if (context.ReadValue("retuneAfterLoadout", retune))
				m_bRadioRetuneAfterLoadout = retune;

			context.EndObject();
		}

		if (context.DoesObjectExist("deploy") && context.StartObject("deploy"))
		{
			bool roleOnMap;
			if (context.ReadValue("roleOnMap", roleOnMap))
				m_bDeployRoleOnMap = roleOnMap;

			context.EndObject();
		}

		if (context.DoesObjectExist("ui") && context.StartObject("ui"))
		{
			if (context.ReadValue("playerListRoles", text))
			{
				text.ToLower();
				if (text == PLAYER_LIST_OFF || text == PLAYER_LIST_FACTION || text == PLAYER_LIST_ALL)
					m_sUiPlayerListRoles = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("ui.playerListRoles '%1' is unknown, using '%2'", text, m_sUiPlayerListRoles));
			}

			context.EndObject();
		}

		string summary = string.Format("cost.mode=%1, locker.defaultCooldownSec=%2, locker.slots=%3, capture.allowed=%4, roles.limitScope=%5, roles.lockAfterFirstChoice=%6, spawn: %7 respawn / %8 join points, radioBackpack=%9", m_sCostMode, m_iLockerCooldownSec, m_iLockerSlots, m_sCaptureAllowed, m_sRoleLimitScope, m_bRoleLockAfterFirstChoice, m_aSpawnRespawnPoints.Count(), m_aSpawnJoinPoints.Count(), QM_SpawnRules.RadioModeName(m_iSpawnRadioBackpack));
		summary += string.Format(", gm.rights=%1, ui.playerListRoles=%2, arsenal.ammo=%3", JoinRights(), m_sUiPlayerListRoles, m_sArsenalAmmo);
		summary += string.Format(", locker.showLoadouts=%1, locker.rolelessSeeAll=%2, locker.takeAssignsRole=%3, locker.menu=%4, locker.faceChoice=%5, locker.strictApply=%6", m_sLockerShowLoadouts, m_bLockerRolelessSeeAll, m_bLockerTakeAssignsRole, m_bLockerMenu, m_bLockerFaceChoice, m_bLockerStrictApply);
		summary += string.Format(", kits.withoutRoles=%1, kits.map=%2, kits.compass=%3, kits.radio=%4", m_bKitsWithoutRoles, m_bKitsMap, m_bKitsCompass, m_bKitsRadio);
		summary += ", camo.override=" + m_bCamoOverride.ToString() + ", camo.sets=" + m_aCamoSets.Count().ToString();
		summary += string.Format(", radio.retuneAfterLoadout=%1, sources.roles=%2, sources.kits=%3, sources.itemRules=%4 (fallback %5)", m_bRadioRetuneAfterLoadout, m_sSourceRoles, m_sSourceKits, m_sSourceItemRules, m_sItemRuleFallback);
		summary += string.Format(", arsenal.guard=%1, arsenal.guardPickups=%2, arsenal.medicalKits=%3, arsenal.enemyWeapons=%4, arsenal.enemyClothing=%5, arsenal.gmSeesAll=%6, arsenal.compatBonItems=%7, arsenal.preserveRoleOverrides=%8",
			m_sArsenalGuard, m_bArsenalGuardPickups, m_bArsenalMedicalKits, m_sArsenalEnemyWeapons, m_sArsenalEnemyClothing, m_bArsenalGmSeesAll, m_bArsenalCompatBonItems, m_bArsenalPreserveRoleOverrides);
		QM_Log.Info("Config", "QM_Config_Loaded", summary);
		return true;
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
		switch (key)
		{
			case "cost.mode": return m_sCostMode;
			case "locker.showLoadouts": return m_sLockerShowLoadouts;
			case "capture.allowed": return m_sCaptureAllowed;
			case "gm.settingsAccess": return m_sGmSettingsAccess;
			case "roles.limitScope": return m_sRoleLimitScope;
			case "arsenal.guard": return m_sArsenalGuard;
			case "arsenal.ammo": return m_sArsenalAmmo;
			case "arsenal.enemyWeapons": return m_sArsenalEnemyWeapons;
			case "arsenal.enemyClothing": return m_sArsenalEnemyClothing;
			case "ui.playerListRoles": return m_sUiPlayerListRoles;
			case "spawn.radioBackpack": return QM_SpawnRules.RadioModeName(m_iSpawnRadioBackpack);
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a text setting
	bool SetSettingText(string key, string value)
	{
		switch (key)
		{
			case "cost.mode": m_sCostMode = value; return true;
			case "locker.showLoadouts": m_sLockerShowLoadouts = value; return true;
			case "capture.allowed": m_sCaptureAllowed = value; return true;
			case "gm.settingsAccess": m_sGmSettingsAccess = value; return true;
			case "roles.limitScope": m_sRoleLimitScope = value; return true;
			case "arsenal.guard": m_sArsenalGuard = value; return true;
			case "arsenal.ammo": m_sArsenalAmmo = value; return true;
			case "arsenal.enemyWeapons": m_sArsenalEnemyWeapons = value; return true;
			case "arsenal.enemyClothing": m_sArsenalEnemyClothing = value; return true;
			case "ui.playerListRoles": m_sUiPlayerListRoles = value; return true;
			case "spawn.radioBackpack":
			{
				if (value == "off")
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_OFF;
				else if (value == "faction")
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_FACTION;
				else
					m_iSpawnRadioBackpack = QM_SpawnRules.RADIO_GROUP;

				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool GetSettingBool(string key)
	{
		switch (key)
		{
			case "locker.menu": return m_bLockerMenu;
			case "locker.faceChoice": return m_bLockerFaceChoice;
			case "locker.strictApply": return m_bLockerStrictApply;
			case "locker.rolelessSeeAll": return m_bLockerRolelessSeeAll;
			case "locker.takeAssignsRole": return m_bLockerTakeAssignsRole;
			case "roles.lockAfterFirstChoice": return m_bRoleLockAfterFirstChoice;
			case "roles.enabled": return m_bRolesEnabled;
			case "arsenal.guardPickups": return m_bArsenalGuardPickups;
			case "arsenal.medicalKits": return m_bArsenalMedicalKits;
			case "arsenal.compatBonItems": return m_bArsenalCompatBonItems;
			case "arsenal.preserveRoleOverrides": return m_bArsenalPreserveRoleOverrides;
			case "arsenal.sidearmForAll": return m_bArsenalSidearmForAll;
			case "arsenal.gmSeesAll": return m_bArsenalGmSeesAll;
			case "deploy.roleOnMap": return m_bDeployRoleOnMap;
			case "radio.retuneAfterLoadout": return m_bRadioRetuneAfterLoadout;
			case "kits.withoutRoles": return m_bKitsWithoutRoles;
			case "kits.map": return m_bKitsMap;
			case "kits.compass": return m_bKitsCompass;
			case "kits.radio": return m_bKitsRadio;
			case "gm.rights.editLocker": return HasGmRight(GM_EDIT_LOCKER);
			case "gm.rights.changeRole": return HasGmRight(GM_CHANGE_ROLE);
			case "gm.rights.settings": return HasGmRight(GM_SETTINGS);
		}

		return false;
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
		m_bKitsMap = (flags & KIT_MAP) != 0;
		m_bKitsCompass = (flags & KIT_COMPASS) != 0;
		m_bKitsRadio = (flags & KIT_RADIO) != 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a switch
	bool SetSettingBool(string key, bool value)
	{
		switch (key)
		{
			case "locker.menu": m_bLockerMenu = value; return true;
			case "locker.faceChoice": m_bLockerFaceChoice = value; return true;
			case "locker.strictApply": m_bLockerStrictApply = value; return true;
			case "locker.rolelessSeeAll": m_bLockerRolelessSeeAll = value; return true;
			case "locker.takeAssignsRole": m_bLockerTakeAssignsRole = value; return true;
			case "roles.lockAfterFirstChoice": m_bRoleLockAfterFirstChoice = value; return true;
			case "roles.enabled": m_bRolesEnabled = value; return true;
			case "arsenal.guardPickups": m_bArsenalGuardPickups = value; return true;
			case "arsenal.medicalKits": m_bArsenalMedicalKits = value; return true;
			case "arsenal.compatBonItems": m_bArsenalCompatBonItems = value; return true;
			case "arsenal.preserveRoleOverrides": m_bArsenalPreserveRoleOverrides = value; return true;
			case "arsenal.sidearmForAll": m_bArsenalSidearmForAll = value; return true;
			case "arsenal.gmSeesAll": m_bArsenalGmSeesAll = value; return true;
			case "deploy.roleOnMap": m_bDeployRoleOnMap = value; return true;
			case "radio.retuneAfterLoadout": m_bRadioRetuneAfterLoadout = value; return true;
			case "kits.withoutRoles": m_bKitsWithoutRoles = value; return true;
			case "kits.map": m_bKitsMap = value; return true;
			case "kits.compass": m_bKitsCompass = value; return true;
			case "kits.radio": m_bKitsRadio = value; return true;
			case "gm.rights.editLocker": SetGmRight(GM_EDIT_LOCKER, value); return true;
			case "gm.rights.changeRole": SetGmRight(GM_CHANGE_ROLE, value); return true;
			case "gm.rights.settings": SetGmRight(GM_SETTINGS, value); return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	int GetSettingInt(string key)
	{
		if (key == "locker.defaultCooldownSec")
			return m_iLockerCooldownSec;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the key is not a number setting
	bool SetSettingInt(string key, int value)
	{
		if (key != "locker.defaultCooldownSec")
			return false;

		m_iLockerCooldownSec = Math.Max(0, value);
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

		context.StartObject("cost");
		context.WriteValue("mode", m_sCostMode);
		context.EndObject();

		context.StartObject("locker");
		context.WriteValue("defaultCooldownSec", m_iLockerCooldownSec);
		context.WriteValue("slots", m_iLockerSlots);
		context.WriteValue("showLoadouts", m_sLockerShowLoadouts);
		context.WriteValue("rolelessSeeAll", m_bLockerRolelessSeeAll);
		context.WriteValue("takeAssignsRole", m_bLockerTakeAssignsRole);
		context.WriteValue("menu", m_bLockerMenu);
		context.WriteValue("faceChoice", m_bLockerFaceChoice);
		context.WriteValue("strictApply", m_bLockerStrictApply);
		context.EndObject();

		context.StartObject("capture");
		context.WriteValue("allowed", m_sCaptureAllowed);
		context.EndObject();

		context.StartObject("gm");
		if (m_aGmRights.Count() == 1)
			context.WriteValue("rights", m_aGmRights[0]);
		else
			context.WriteValue("rights", m_aGmRights);
		context.WriteValue("settingsAccess", m_sGmSettingsAccess);
		context.EndObject();

		context.StartObject("roles");
		context.WriteValue("enabled", m_bRolesEnabled);
		context.WriteValue("limitScope", m_sRoleLimitScope);
		context.WriteValue("lockAfterFirstChoice", m_bRoleLockAfterFirstChoice);
		context.EndObject();

		context.StartObject("spawn");
		context.WriteValue("respawnPoints", m_aSpawnRespawnPoints);
		context.WriteValue("joinPoints", m_aSpawnJoinPoints);
		context.WriteValue("radioBackpack", QM_SpawnRules.RadioModeName(m_iSpawnRadioBackpack));
		context.EndObject();

		context.StartObject("sources");
		context.WriteValue("roles", m_sSourceRoles);
		context.WriteValue("kits", m_sSourceKits);
		context.WriteValue("itemRules", m_sSourceItemRules);
		context.WriteValue("itemRuleFallback", m_sItemRuleFallback);
		context.EndObject();

		context.StartObject("kits");
		context.WriteValue("withoutRoles", m_bKitsWithoutRoles);
		context.WriteValue("map", m_bKitsMap);
		context.WriteValue("compass", m_bKitsCompass);
		context.WriteValue("radio", m_bKitsRadio);
		context.EndObject();

		context.StartObject("camo");
		context.WriteValue("override", m_bCamoOverride);
		context.WriteValue("sets", m_aCamoSets);
		context.EndObject();

		context.StartObject("radio");
		context.WriteValue("retuneAfterLoadout", m_bRadioRetuneAfterLoadout);
		context.EndObject();

		context.StartObject("ui");
		context.WriteValue("playerListRoles", m_sUiPlayerListRoles);
		context.EndObject();

		context.StartObject("deploy");
		context.WriteValue("roleOnMap", m_bDeployRoleOnMap);
		context.EndObject();

		context.StartObject("arsenal");
		context.WriteValue("guard", m_sArsenalGuard);
		context.WriteValue("ammo", m_sArsenalAmmo);
		context.WriteValue("guardPickups", m_bArsenalGuardPickups);
		context.WriteValue("medicalKits", m_bArsenalMedicalKits);
		context.WriteValue("compatBonItems", m_bArsenalCompatBonItems);
		context.WriteValue("preserveRoleOverrides", m_bArsenalPreserveRoleOverrides);
		context.WriteValue("sidearmForAll", m_bArsenalSidearmForAll);
		context.WriteValue("gmSeesAll", m_bArsenalGmSeesAll);
		context.WriteValue("enemyWeapons", m_sArsenalEnemyWeapons);
		context.WriteValue("enemyClothing", m_sArsenalEnemyClothing);
		context.EndObject();

		return context.SaveToFile(QM_Paths.CONFIG);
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

		return QM_SourceRegistry.OWN;
	}

	//------------------------------------------------------------------------------------------------
	//! "allow" or "block", with allowPickup also "pickup"; anything else keeps the current value with a warning
	protected static string ReadEnemySwitch(notnull JsonLoadContext context, string key, string current, bool allowPickup)
	{
		string text;
		if (!context.ReadValue(key, text) || text.IsEmpty())
			return current;

		text.ToLower();
		if (text == ENEMY_ALLOW || text == ENEMY_BLOCK || (allowPickup && text == ENEMY_PICKUP))
			return text;

		string known = "allow or block";
		if (allowPickup)
			known = "allow, pickup or block";

		QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("arsenal.%1 '%2' is unknown (%3), using '%4'", key, text, known, current));
		return current;
	}
}
