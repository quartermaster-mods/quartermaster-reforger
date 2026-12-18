//! Base kit of a role for one faction: a loadout string, captured at the locker or written by hand
//! One entry of baseKitItems (Ben, 9 December 2026): an item added after the base kit, for example map, compass and
//! the unit's radio for every role
class QM_BaseKitItem
{
	//! Faction key, or "*" for every faction
	string m_sFaction = "*";
	ResourceName m_sPrefab;
	int m_iCount = 1;
}

class QM_BaseKitEntry
{
	//! Faction key, or "*" for every faction without its own entry
	string m_sFaction;

	//! Character prefab the kit was captured on (information for the admin; the applier checks compatibility)
	ResourceName m_sCharacterPrefab;

	//! The gear: "gear" in roles.json (stage 2, QM_LoadoutModel); converted from "data" when the file has none
	ref QM_LoadoutModel m_Gear;

	//! "data": the vanilla loadout string, kept for one release so older QM versions still read the kit
	string m_sData;

	//------------------------------------------------------------------------------------------------
	//! The gear, converted from "data" on first use if the file had no "gear"
	QM_LoadoutModel GetGear()
	{
		if (!m_Gear && !m_sData.IsEmpty())
		{
			string factionKey;
			m_Gear = QM_LoadoutModel.FromVanilla(m_sData, factionKey);
		}

		return m_Gear;
	}

	//! Prefab per quick slot, reported by the admin who saved the kit (QM_QuickSlots)
	ref array<string> m_aQuickSlots = {};
}

//! One role from roles.json (design: Data files and schemas, roles.json).
class QM_Role
{
	string m_sId;

	//! Display name; a string table key such as "#AR-Role_Medic" is translated by the deploy menu
	string m_sName;

	//! Faction key, or "*" for every playable faction
	string m_sFaction;

	//! Whitelist profile (M4)
	string m_sWhitelist;

	//! Players per group or faction, 0 = no limit; only used when quartermaster.json enables role limits
	int m_iLimit;

	//! Other role names that mean this role: names of vanilla loadouts (for the prefab, see
	//! QM_RoleService.ResolvePrefab) and foreign role names, for example from MCF
	ref array<string> m_aAliases = {};

	//! Vanilla specialist role for the perks of update 1.8 (character labels such as ROLE_MEDIC)
	string m_sVanillaRole;

	//! Character prefab for spawn, deploy menu icon and preview; empty: see QM_RoleService.ResolvePrefab
	ResourceName m_sCharacterPrefab;

	//! "factionPrefabs": the character of a "*" role per faction key, set by the setup assistant's camouflage choice;
	//! it wins over characterPrefab for that faction (GetCharacterPrefab)
	ref map<string, ResourceName> m_mFactionPrefabs = new map<string, ResourceName>();

	//! EEditableEntityLabel of the deploy menu icon, for example ROLE_MEDIC (see QM_RoleService.ResolveIconPrefab)
	string m_sIconLabel;

	//! Base kits per faction; none for the character's faction: the automatic base kit
	ref array<ref QM_BaseKitEntry> m_aBaseKits = {};

	//! baseKitItems of the role, added after the base kit (see QM_RoleStore.GetBaseKitItems)
	ref array<ref QM_BaseKitItem> m_aBaseKitItems = {};

	bool m_bActive = true;

	//! Hidden in the deploy menu until a Game Master gives it to a player (GM attribute "QM role")
	bool m_bGmOnly;

	//------------------------------------------------------------------------------------------------
	//! \return the character for the faction: its factionPrefabs entry, else characterPrefab (may be empty)
	ResourceName GetCharacterPrefab(string factionKey)
	{
		ResourceName prefab;
		if (m_mFactionPrefabs.Find(factionKey, prefab) && !prefab.IsEmpty())
			return prefab;

		return m_sCharacterPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the base kit for the faction, else the "*" entry, else null
	QM_BaseKitEntry FindBaseKit(string factionKey)
	{
		QM_BaseKitEntry any;
		foreach (QM_BaseKitEntry entry : m_aBaseKits)
		{
			if (entry.m_sFaction == factionKey)
				return entry;

			if (entry.m_sFaction == QM_RoleStore.ANY_FACTION)
				any = entry;
		}

		return any;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the faction's own entry (never the "*" entry) or adds one
	void SetBaseKit(string factionKey, ResourceName characterPrefab, string data)
	{
		QM_BaseKitEntry target;
		foreach (QM_BaseKitEntry entry : m_aBaseKits)
		{
			if (entry.m_sFaction == factionKey)
				target = entry;
		}

		if (!target)
		{
			target = new QM_BaseKitEntry();
			target.m_sFaction = factionKey;
			m_aBaseKits.Insert(target);
		}

		target.m_sCharacterPrefab = characterPrefab;
		target.m_sData = data;
		target.m_Gear = null;
		target.GetGear();
		target.m_aQuickSlots.Clear();
	}
}

//! Server-side store of $profile:Quartermaster/roles.json. A missing file is written with the default catalog.
class QM_RoleStore
{
	protected static ref QM_RoleStore s_Instance;

	protected static const int VERSION = 1;
	protected static const int MAX_ID_LENGTH = 32;
	static const string ANY_FACTION = "*";

	protected ref array<ref QM_Role> m_aRoles = {};

	//! Top-level baseKitItems: added for every role after its base kit
	protected ref array<ref QM_BaseKitItem> m_aBaseKitItems = {};

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
	static QM_RoleStore Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_RoleStore();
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
		QM_RoleStore loaded = new QM_RoleStore();
		if (!loaded.Load())
			return false;

		s_Instance = loaded;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a separate copy of roles.json for the setup assistant to change and save; the live state stays
	//! until the reload. \return null if the file was refused
	static QM_RoleStore LoadCopy()
	{
		QM_RoleStore copy = new QM_RoleStore();
		if (!copy.Load())
			return null;

		return copy;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a store with the default role catalog, not saved yet (setup assistant)
	static QM_RoleStore CreateDefault()
	{
		QM_RoleStore store = new QM_RoleStore();
		store.FillDefaultCatalog();
		return store;
	}

	//------------------------------------------------------------------------------------------------
	//! Writes roles.json and keeps the previous file as roles.json.bak
	bool SaveWithBackup()
	{
		// Only the first write of a mission keeps roles.json.bak, so the file as it was before the first change
		// survives a second change (Ben, 10 December 2026: two setup saves left only the first one's result)
		if (!s_bBackupWritten && FileIO.FileExists(QM_Paths.ROLES))
		{
			string backup = QM_Paths.ROLES + ".bak";
			FileIO.DeleteFile(backup);
			FileIO.CopyFile(QM_Paths.ROLES, backup);
			s_bBackupWritten = true;
		}

		return Save();
	}

	//! roles.json.bak written in this mission (setup page and role manager share it)
	protected static bool s_bBackupWritten;

	//------------------------------------------------------------------------------------------------
	//! All roles in file order
	array<ref QM_Role> GetRoles()
	{
		return m_aRoles;
	}

	//------------------------------------------------------------------------------------------------
	QM_Role Find(string id)
	{
		foreach (QM_Role role : m_aRoles)
		{
			if (role.m_sId == id)
				return role;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	void Reload()
	{
		Load();
	}

	//------------------------------------------------------------------------------------------------
	protected bool Load()
	{
		m_aRoles.Clear();

		if (!FileIO.FileExists(QM_Paths.ROLES))
		{
			FillDefaultCatalog();
			if (Save())
				QM_Log.Info("Roles", "QM_Roles_Created", string.Format("%1 with %2 default roles", QM_Paths.ROLES, m_aRoles.Count()));

			return true;
		}

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.ROLES))
		{
			QM_Log.Error("Roles", "QM_Config_Invalid", "roles.json is not valid JSON, no QM roles are offered");
			return false;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Roles", "QM_Config_Invalid", string.Format("roles.json version %1 is newer than this QM version (%2), no QM roles are offered", version, VERSION));
			return false;
		}

		int count;
		if (!context.StartArray("roles", count))
		{
			QM_Log.Warn("Roles", "QM_Config_Invalid", "roles.json has no 'roles' list");
			return false;
		}

		set<string> ids = new set<string>();
		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_Role role = new QM_Role();
			context.ReadValue("id", role.m_sId);
			context.ReadValue("name", role.m_sName);
			context.ReadValue("faction", role.m_sFaction);
			context.ReadValue("whitelist", role.m_sWhitelist);
			context.ReadValue("vanillaRole", role.m_sVanillaRole);
			context.ReadValue("characterPrefab", role.m_sCharacterPrefab);
			context.ReadValue("iconLabel", role.m_sIconLabel);
			context.ReadValue("aliases", role.m_aAliases);
			if (!role.m_aAliases)
				role.m_aAliases = {};

			int number;
			if (context.ReadValue("limit", number))
				role.m_iLimit = Math.Max(0, number);

			bool active;
			if (context.ReadValue("active", active))
				role.m_bActive = active;

			bool gmOnly;
			if (context.ReadValue("gmOnly", gmOnly))
				role.m_bGmOnly = gmOnly;

			ReadBaseKits(context, role);
			ReadFactionPrefabs(context, role);
			ReadBaseKitItems(context, "role " + role.m_sId, role.m_aBaseKitItems);

			context.EndObject();

			string problem = Validate(role, ids);
			if (!problem.IsEmpty())
			{
				QM_Log.Warn("Roles", "QM_Config_Invalid", string.Format("roles.json entry %1 skipped: %2", i + 1, problem));
				continue;
			}

			ids.Insert(role.m_sId);
			m_aRoles.Insert(role);
		}

		context.EndArray();
		ReadBaseKitItems(context, "all roles", m_aBaseKitItems);
		QM_Log.Info("Roles", "QM_Roles_Loaded", string.Format("%1 roles, %2 base kit items for all roles", m_aRoles.Count(), m_aBaseKitItems.Count()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! "baseKitItems": [ { "prefab", "count" (1-50, default 1), "faction" (default "*") } ]
	protected void ReadBaseKitItems(JsonLoadContext context, string owner, notnull array<ref QM_BaseKitItem> target)
	{
		int count;
		if (!context.StartArray("baseKitItems", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_BaseKitItem item = new QM_BaseKitItem();
			string prefab;
			context.ReadValue("prefab", prefab);
			context.ReadValue("faction", item.m_sFaction);
			int number;
			if (context.ReadValue("count", number))
				item.m_iCount = number;

			context.EndObject();
			if (item.m_sFaction.IsEmpty())
				item.m_sFaction = ANY_FACTION;

			if (prefab.IsEmpty() || item.m_iCount < 1 || item.m_iCount > 50)
			{
				QM_Log.Warn("Roles", "QM_Config_Invalid", string.Format("%1: base kit item %2 skipped, it needs a prefab and a count of 1 to 50", owner, i + 1));
				continue;
			}

			item.m_sPrefab = prefab;
			target.Insert(item);
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! Items added after the base kit: the entries for all roles, then the role's, each for "*" or the faction
	void GetBaseKitItems(QM_Role role, string factionKey, notnull array<ref QM_BaseKitItem> outItems)
	{
		outItems.Clear();
		foreach (QM_BaseKitItem item : m_aBaseKitItems)
		{
			if (item.m_sFaction == ANY_FACTION || item.m_sFaction == factionKey)
				outItems.Insert(item);
		}

		if (!role)
			return;

		foreach (QM_BaseKitItem item : role.m_aBaseKitItems)
		{
			if (item.m_sFaction == ANY_FACTION || item.m_sFaction == factionKey)
				outItems.Insert(item);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the radio of the base kit for every role, empty if none
	ResourceName GetBaseKitRadio()
	{
		foreach (QM_BaseKitItem item : m_aBaseKitItems)
		{
			if (QM_BaseKit.IsRadio(item.m_sPrefab))
				return item.m_sPrefab;
		}

		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Setup page: the radio every role gets. Radios in the top-level baseKitItems are replaced; empty: none
	void SetBaseKitRadio(ResourceName radio)
	{
		for (int i = m_aBaseKitItems.Count() - 1; i >= 0; i--)
		{
			if (QM_BaseKit.IsRadio(m_aBaseKitItems[i].m_sPrefab))
				m_aBaseKitItems.Remove(i);
		}

		if (radio.IsEmpty())
			return;

		QM_BaseKitItem item = new QM_BaseKitItem();
		item.m_sPrefab = radio;
		m_aBaseKitItems.Insert(item);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WriteBaseKitItems(PrettyJsonSaveContext context, notnull array<ref QM_BaseKitItem> items)
	{
		if (items.IsEmpty())
			return;

		int count = items.Count();
		context.StartArray("baseKitItems", count);
		foreach (QM_BaseKitItem item : items)
		{
			context.StartObject();
			string prefab = item.m_sPrefab;
			context.WriteValue("prefab", prefab);
			if (item.m_iCount != 1)
				context.WriteValue("count", item.m_iCount);

			if (item.m_sFaction != ANY_FACTION)
				context.WriteValue("faction", item.m_sFaction);

			context.EndObject();
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! "factionPrefabs": [ { "faction", "characterPrefab" } ]
	protected void ReadFactionPrefabs(JsonLoadContext context, QM_Role role)
	{
		int count;
		if (!context.StartArray("factionPrefabs", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			string factionKey;
			string prefab;
			context.ReadValue("faction", factionKey);
			context.ReadValue("characterPrefab", prefab);
			context.EndObject();
			if (!factionKey.IsEmpty() && !prefab.IsEmpty())
				role.m_mFactionPrefabs.Set(factionKey, prefab);
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! "baseKits": [ { "faction", "characterPrefab", "data" } ]; entries without faction or data are skipped
	protected void ReadBaseKits(JsonLoadContext context, QM_Role role)
	{
		int count;
		if (!context.StartArray("baseKits", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_BaseKitEntry entry = new QM_BaseKitEntry();
			context.ReadValue("faction", entry.m_sFaction);
			context.ReadValue("characterPrefab", entry.m_sCharacterPrefab);
			context.ReadValue("data", entry.m_sData);
			// "gear" (stage 2): DoesObjectExist first, as in QM_LoadoutStore.Load
			if (context.DoesObjectExist("gear") && context.StartObject("gear"))
			{
				entry.m_Gear = QM_LoadoutModel.Read(context);
				context.EndObject();
			}

			QM_LoadoutStore.ReadQuickSlots(context, entry.m_aQuickSlots);
			context.EndObject();

			if (entry.m_sFaction.IsEmpty() || !entry.GetGear())
			{
				QM_Log.Warn("Roles", "QM_Config_Invalid", string.Format("role %1: base kit %2 skipped, it needs a faction and readable gear ('gear' or 'data')", role.m_sId, i + 1));
				continue;
			}

			role.m_aBaseKits.Insert(entry);
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! \return empty if valid, otherwise the reason
	protected string Validate(QM_Role role, set<string> knownIds)
	{
		if (!IsValidId(role.m_sId))
			return string.Format("id '%1' must use a-z, 0-9, _ and -, up to %2 characters", role.m_sId, MAX_ID_LENGTH);

		if (knownIds.Contains(role.m_sId))
			return string.Format("id '%1' is used twice", role.m_sId);

		if (role.m_sName.IsEmpty())
			return string.Format("'%1' has no name", role.m_sId);

		// The name travels in the replicated role slot table, separated by | and line breaks
		if (role.m_sName.Contains("|") || role.m_sName.Contains("\n"))
			return string.Format("the name of '%1' must not contain | or line breaks", role.m_sId);

		if (role.m_sFaction.IsEmpty())
			return string.Format("'%1' has no faction (use \"*\" for every faction)", role.m_sId);

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Default catalog (design: Roles, spawn and restart). The names are vanilla string table keys,
	//! so the deploy menu shows them in every game language without QM strings.
	protected void FillDefaultCatalog()
	{
		// Aliases are vanilla loadout names, so each role finds the faction's matching character for icon and preview
		AddDefault("sl", "#AR-Role_SquadLeader", "ROLE_LEADER", {"#AR-Role_Officer"});
		AddDefault("tl", "#AR-Role_TeamLeader", "ROLE_SCOUT", {"#AR-Role_Scout"});
		AddDefault("rifleman", "#AR-Role_Rifleman", "ROLE_RIFLEMAN", {});
		AddDefault("mg", "#AR-Role_MachineGunner", "ROLE_MACHINEGUNNER", {"#AR-Role_AutomaticRifleman"});
		AddDefault("gl", "#AR-Role_Grenadier", "ROLE_GRENADIER", {});
		AddDefault("medic", "#AR-Role_Medic", "ROLE_MEDIC", {"#AR-Role_CombatMedic"});
		AddDefault("rto", "#AR-Role_RadioOperator", "ROLE_RADIOOPERATOR", {"#AR-Role_RTO", "#AR-Role_Scout_RTO"});
		AddDefault("engineer", "#AR-Role_Sapper", "ROLE_SAPPER", {});
		AddDefault("at", "#AR-Role_AntiTank", "ROLE_ANTITANK", {"#AR-Role_LightAT"});
		AddDefault("marksman", "#AR-Role_Sharpshooter", "ROLE_SHARPSHOOTER", {"#AR-Role_Sniper", "#AR-Role_Scout_Sharpshooter"});

		// Vanilla specialist actions: medics treat at support stations, sappers build and repair
		Find("medic").m_sVanillaRole = "ROLE_MEDIC";
		Find("engineer").m_sVanillaRole = "ROLE_SAPPER";
	}

	//------------------------------------------------------------------------------------------------
	protected void AddDefault(string id, string name, string iconLabel, notnull array<string> aliases)
	{
		QM_Role role = new QM_Role();
		role.m_sId = id;
		role.m_sName = name;
		role.m_sFaction = ANY_FACTION;
		role.m_sWhitelist = id;
		role.m_sIconLabel = iconLabel;
		role.m_aAliases.Copy(aliases);
		m_aRoles.Insert(role);
	}

	//------------------------------------------------------------------------------------------------
	//! Writes roles.json (after a base kit capture). Server only.
	bool Save()
	{
		if (!QM_Paths.EnsureDirectory())
		{
			QM_Log.Error("Roles", "QM_Config_Invalid", "cannot create " + QM_Paths.DIRECTORY);
			return false;
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);

		int count = m_aRoles.Count();
		context.StartArray("roles", count);
		foreach (QM_Role role : m_aRoles)
		{
			context.StartObject();
			context.WriteValue("id", role.m_sId);
			context.WriteValue("name", role.m_sName);
			context.WriteValue("faction", role.m_sFaction);
			context.WriteValue("active", role.m_bActive);
			if (role.m_bGmOnly)
				context.WriteValue("gmOnly", true);
			context.WriteValue("whitelist", role.m_sWhitelist);
			context.WriteValue("limit", role.m_iLimit);
			context.WriteValue("iconLabel", role.m_sIconLabel);
			context.WriteValue("aliases", role.m_aAliases);
			context.WriteValue("vanillaRole", role.m_sVanillaRole);
			// As text: a ResourceName is written as its GUID alone, which admins cannot read
			string characterPrefab = role.m_sCharacterPrefab;
			context.WriteValue("characterPrefab", characterPrefab);
			if (!role.m_mFactionPrefabs.IsEmpty())
			{
				int prefabCount = role.m_mFactionPrefabs.Count();
				context.StartArray("factionPrefabs", prefabCount);
				foreach (string factionKey, ResourceName prefab : role.m_mFactionPrefabs)
				{
					context.StartObject();
					context.WriteValue("faction", factionKey);
					string prefabText = prefab;
					context.WriteValue("characterPrefab", prefabText);
					context.EndObject();
				}

				context.EndArray();
			}

			WriteBaseKitItems(context, role.m_aBaseKitItems);
			int kitCount = role.m_aBaseKits.Count();
			context.StartArray("baseKits", kitCount);
			foreach (QM_BaseKitEntry entry : role.m_aBaseKits)
			{
				context.StartObject();
				context.WriteValue("faction", entry.m_sFaction);
				string kitPrefab = entry.m_sCharacterPrefab;
				context.WriteValue("characterPrefab", kitPrefab);
				QM_LoadoutModel gear = entry.GetGear();
				if (gear)
				{
					context.StartObject("gear");
					gear.Write(context);
					context.EndObject();
				}

				// As in loadouts.json: the vanilla text only while it could not be read into "gear"
				if (!gear && !entry.m_sData.IsEmpty())
					context.WriteValue("data", entry.m_sData);

				if (QM_QuickSlots.HasEntries(entry.m_aQuickSlots))
					context.WriteValue("quickSlots", entry.m_aQuickSlots);

				context.EndObject();
			}

			context.EndArray();
			context.EndObject();
		}

		context.EndArray();
		WriteBaseKitItems(context, m_aBaseKitItems);

		if (!context.SaveToFile(QM_Paths.ROLES))
		{
			QM_Log.Error("Roles", "QM_Config_Invalid", "cannot write " + QM_Paths.ROLES);
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsValidId(string id)
	{
		if (id.IsEmpty() || id.Length() > MAX_ID_LENGTH)
			return false;

		for (int i = 0; i < id.Length(); i++)
		{
			if (!"abcdefghijklmnopqrstuvwxyz0123456789_-".Contains(id.Get(i)))
				return false;
		}

		return true;
	}
}
