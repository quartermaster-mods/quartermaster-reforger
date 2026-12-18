//! One group of a whitelist profile: categories it releases, optionally narrowed to "allow", or derived ammo
class QM_RuleGroup
{
	string m_sName;

	//! "ammo": "derived" (magazines that fit an allowed weapon)
	bool m_bDerived;

	ref array<string> m_aCategories = {};

	//! Prefab GUIDs (QM_LoadoutApplier.ToGuid). With categories: only these prefabs of the categories; alone: these prefabs
	ref set<string> m_Allow = new set<string>();

	//! "max": prefab GUID -> how many a player may carry
	ref map<string, int> m_mMax = new map<string, int>();
}

//------------------------------------------------------------------------------------------------
//! A whitelist profile (design: whitelist.json). Allowed is the union of its groups; "deny" wins over everything.
class QM_RuleProfile
{
	string m_sId;
	ref array<ref QM_RuleGroup> m_aGroups = {};
	ref set<string> m_Deny = new set<string>();
	bool m_bDerivedAmmo;

	//! Wells of the weapons the profile allows (derived ammo), built on first use by QM_RuleEngine
	ref set<string> m_Wells;

	//------------------------------------------------------------------------------------------------
	//! \return how many of the prefab a player may carry, -1 for no limit. Groups release, so the highest "max"
	//! of any group (everyone included) applies.
	int MaxOf(string guid)
	{
		int result = -1;
		foreach (QM_RuleGroup group : m_aGroups)
		{
			int max;
			if (group.m_mMax.Find(guid, max) && max > result)
				result = max;
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	int CountMax()
	{
		int count;
		foreach (QM_RuleGroup group : m_aGroups)
			count += group.m_mMax.Count();

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Text form for the owner (QM_ClientRules). One line each: ID, derived ammo (0/1), deny GUIDs, then one line
	//! per group "name|categories|allow GUIDs" (comma-separated lists). IDs, names, categories and GUIDs hold no
	//! line breaks, pipes or commas.
	string Encode()
	{
		int derived;
		if (m_bDerivedAmmo)
			derived = 1;

		// No string.Format for the lists: it cuts its result at about 8000 characters (1361 GUIDs left 482)
		string text = m_sId + "\n" + derived.ToString() + "\n" + JoinSet(m_Deny);
		foreach (QM_RuleGroup group : m_aGroups)
		{
			string categories;
			foreach (int i, string category : group.m_aCategories)
			{
				if (i > 0)
					categories += ",";

				categories += category;
			}

			text += "\n" + group.m_sName + "|" + categories + "|" + JoinSet(group.m_Allow);
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	static QM_RuleProfile Decode(string text)
	{
		array<string> lines = {};
		text.Split("\n", lines, false);
		if (lines.Count() < 3 || lines[0].IsEmpty())
			return null;

		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = lines[0];
		profile.m_bDerivedAmmo = lines[1].ToInt() == 1;
		SplitInto(lines[2], profile.m_Deny);

		for (int i = 3; i < lines.Count(); i++)
		{
			array<string> parts = {};
			lines[i].Split("|", parts, false);
			if (parts.Count() < 3)
				continue;

			QM_RuleGroup group = new QM_RuleGroup();
			group.m_sName = parts[0];
			parts[1].Split(",", group.m_aCategories, true);
			SplitInto(parts[2], group.m_Allow);
			profile.m_aGroups.Insert(group);
		}

		return profile;
	}

	//------------------------------------------------------------------------------------------------
	protected static string JoinSet(notnull set<string> values)
	{
		string text;
		foreach (int i, string value : values)
		{
			if (i > 0)
				text += ",";

			text += value;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected static void SplitInto(string text, notnull set<string> outValues)
	{
		array<string> values = {};
		text.Split(",", values, true);
		foreach (string value : values)
			outValues.Insert(value);
	}
}

//------------------------------------------------------------------------------------------------
//! Reads the item rules of $profile:Quartermaster/whitelist.json on the server (design: whitelist.json, M4).
//! JSON objects cannot be listed by key, so the store reads the profiles the roles and "factionDefaults" name, and
//! in each profile the fixed group names of the design. "extraItems" in the same file is read by QM_ExtraItems.
class QM_RuleStore
{
	static const string ANY_FACTION = "*";
	static const string UNCLASSIFIED_DENY = "deny";
	static const string UNCLASSIFIED_ALLOW = "allow";

	protected static ref QM_RuleStore s_Instance;

	protected ref map<string, ref QM_RuleProfile> m_mProfiles = new map<string, ref QM_RuleProfile>();
	protected ref map<string, string> m_mFactionDefaults = new map<string, string>();
	protected string m_sUnclassified = UNCLASSIFIED_DENY;
	//! IFAK item GUIDs from "medicalIfak"; null: the list is missing, the default applies (GetDefaultIfak)
	protected ref set<string> m_IfakFromFile;
	//! whitelist.json "everyone" allow and deny: for players without a profile too (roles off, BON items)
	protected ref set<string> m_EveryoneAllow = new set<string>();
	protected ref set<string> m_EveryoneDeny = new set<string>();
	//! whitelist.json names "unclassified" itself
	protected bool m_bUnclassifiedSet;
	protected ref QM_RuleContext m_Context;

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
	//! \return true once the rules were loaded; entities that ask during world init must not trigger the load (the
	//! role catalog it reads may not be ready then)
	static bool IsLoaded()
	{
		return s_Instance != null;
	}

	//------------------------------------------------------------------------------------------------
	static QM_RuleStore Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_RuleStore();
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
		QM_RuleStore loaded = new QM_RuleStore();
		if (!loaded.Load())
			return false;

		s_Instance = loaded;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	QM_RuleProfile FindProfile(string id)
	{
		if (id.IsEmpty())
			return null;

		return m_mProfiles.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	//! The IDs of the loaded profiles, sorted, one per line (arsenal browser targets)
	string GetProfileIdList()
	{
		array<string> ids = {};
		foreach (string id, QM_RuleProfile profile : m_mProfiles)
			ids.Insert(id);

		ids.Sort();
		string list;
		foreach (string profileId : ids)
			list += profileId + "\n";

		return list;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the profile ID of the faction's default, else of "*", else empty
	string GetFactionDefault(string factionKey)
	{
		string id;
		if (m_mFactionDefaults.Find(factionKey, id))
			return id;

		m_mFactionDefaults.Find(ANY_FACTION, id);
		return id;
	}

	//------------------------------------------------------------------------------------------------
	bool AllowsUnclassified()
	{
		return m_sUnclassified == UNCLASSIFIED_ALLOW;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: builds the switches again on the next query, after quartermaster.json values changed in the GM
	void ResetContext()
	{
		m_Context = null;
	}

	//------------------------------------------------------------------------------------------------
	//! The switches that apply to every profile, built once (whitelist.json and quartermaster.json are read at start only)
	QM_RuleContext GetContext()
	{
		if (m_Context)
			return m_Context;

		m_Context = new QM_RuleContext();
		m_Context.m_bUnclassifiedAllow = AllowsUnclassified();
		QM_Config config = QM_Config.Get();
		m_Context.m_bMedicalKitsAllow = config.m_bArsenalMedicalKits;
		m_Context.m_bBonItemsAllow = config.m_bArsenalCompatBonItems;
		// "pickup" blocks the arsenal like "block"; the guard lets picked-up enemy weapons and ammo through
		m_Context.m_bBlockEnemyWeapons = config.m_sArsenalEnemyWeapons != QM_Config.ENEMY_ALLOW;
		m_Context.m_bEnemyWeaponsPickup = config.m_sArsenalEnemyWeapons == QM_Config.ENEMY_PICKUP;
		m_Context.m_bBlockEnemyClothing = config.m_sArsenalEnemyClothing == QM_Config.ENEMY_BLOCK;
		m_Context.m_sAmmoMode = config.m_sArsenalAmmo;
		m_Context.m_bBuildsFactionWells = true;
		// Roles off: nobody has a profile, and items no arsenal lists (helper items of mods such as BON Action
		// Animations) come from scripts, not from a crate; only a whitelist "unclassified": "deny" refuses them then
		m_Context.m_bNoProfileUnclassifiedAllow = m_Context.m_bUnclassifiedAllow || (!config.m_bRolesEnabled && !m_bUnclassifiedSet);
		foreach (string everyoneAllowed : m_EveryoneAllow)
			m_Context.m_NoProfileAllow.Insert(everyoneAllowed);

		foreach (string everyoneDenied : m_EveryoneDeny)
			m_Context.m_NoProfileDeny.Insert(everyoneDenied);

		QM_ArsenalBrowser.Get().GetEveryoneDeny(m_Context.m_NoProfileDeny);
		QM_ArsenalBrowser.Get().GetEveryoneAllow(m_Context.m_NoProfileAllow);
		// The arsenal browser's IFAK (target "IFAK (normal roles)") wins over whitelist.json
		if (QM_ArsenalBrowser.Get().GetIfak(m_Context.m_Ifak))
		{
		}
		else if (m_IfakFromFile)
		{
			foreach (string guid : m_IfakFromFile)
				m_Context.m_Ifak.Insert(guid);
		}
		else
		{
			array<ResourceName> defaults = {};
			GetDefaultIfak(defaults);
			foreach (ResourceName prefab : defaults)
				m_Context.m_Ifak.Insert(QM_LoadoutApplier.ToGuid(prefab));
		}

		return m_Context;
	}

	//------------------------------------------------------------------------------------------------
	//! The IFAK when whitelist.json has no "medicalIfak": what every soldier carries to treat himself and a buddy,
	//! without the medic's drugs and infusions (Ben, 4 December 2026). GUIDs from the arsenal catalogs:
	//! InventoryItems_EntityCatalog_US.conf:1155/1174/1184, _USSR.conf:857/876, and the ACE Medical catalogs
	//! (ACE_InventoryItems_EntityCatalog_Medical.conf in ACE Medical Core, Breathing and Circulation). Prefab paths
	//! only, no ACE classes: without ACE these entries match nothing. A local list, no static table (CLAUDE.md rule 3).
	static void GetDefaultIfak(notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Copy({
			"{A81F501D3EF6F38E}Prefabs/Items/Medicine/FieldDressing_01/FieldDressing_US_01.et",
			"{C3F1FA1E2EC2B345}Prefabs/Items/Medicine/FieldDressing_01/FieldDressing_USSR_01.et",
			"{D70216B1B2889129}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_US_01.et",
			"{80E75A71C29190DB}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_USSR_01.et",
			"{0D9A5DCF89AE7AA9}Prefabs/Items/Medicine/MorphineInjection_01/MorphineInjection_01.et",
			"{5B2FD067D70C1E8F}Prefabs/Items/Medicine/EpinephrineInjection/ACE_Medical_EpinephrineInjection.et",
			"{79379D4E43B29B88}Prefabs/Items/Medicine/ChestSeal/ACE_Medical_ChestSeal.et",
			"{661744F5F88B401C}Prefabs/Items/Medicine/NCDKit/ACE_Medical_NCDKit.et",
			"{498EBFCE4936F47B}Prefabs/Items/Medicine/KingLT/ACE_Medical_KingLT.et",
			"{FDFA3EAC0D60C65F}Prefabs/Items/Medicine/OxygenMask/ACE_Medical_OxygenMask.et",
			"{58CF3AB87C441295}Prefabs/Items/Medicine/AmmoniumCarbonatePackage/ACE_Medical_AmmoniumCarbonatePackage.et"
		});
	}

	//------------------------------------------------------------------------------------------------
	//! Server: writes a whitelist.json without rules on the first start, so admins find the file and its keys.
	//! It restricts nothing: no profile means no role rules, as without the file. QM never overwrites it.
	//! Written as text (FileIO.OpenFile, FileHandle.WriteLine, as SCR_FileIOHelper.WriteFileContent,
	//! SCR_FileIOHelper.c:360-389) to keep the help lines on top and the keys in reading order.
	static void WriteStarterFile()
	{
		if (FileIO.FileExists(QM_Paths.WHITELIST) || !QM_Paths.EnsureDirectory())
			return;

		FileHandle file = FileIO.OpenFile(QM_Paths.WHITELIST, FileMode.WRITE);
		if (!file)
		{
			QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", "could not create whitelist.json");
			return;
		}

		array<string> lines = {
			"{",
			"  \"help\": [",
			"    \"This file has no rules yet: every role may take what its faction's arsenal offers. QM does not overwrite it.\",",
			"    \"profiles: what a role may take from arsenal crates. roles.json names each role's profile in its whitelist field.\",",
			"    \"factionDefaults: the profile for roles without one of their own, per faction key, or * for all factions.\",",
			"    \"extraItems: items of other factions or mods per faction key. Example: US: [USSR:rifle] adds the USSR rifles to the US crates.\",",
			"    \"Keep the file valid JSON (no comma after the last entry), else QM ignores all of it. Restart the server after a change.\",",
			"    \"Full example and reference: https://github.com/quartermaster-mods/quartermaster-reforger (docs/examples/whitelist.json, docs/ADMIN.md)\"",
			"  ],",
			"  \"version\": 1,",
			"  \"unclassified\": \"deny\",",
			"  \"profiles\": {},",
			"  \"factionDefaults\": {},",
			"  \"extraItems\": {}",
			"}"
		};

		foreach (string line : lines)
			file.WriteLine(line);

		file.Close();
		QM_Log.Info("Arsenal", "QM_Whitelist_Created", "whitelist.json created without rules; see its help lines");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Load()
	{
		if (!FileIO.FileExists(QM_Paths.WHITELIST))
		{
			QM_Log.Info("Arsenal", "QM_Whitelist_Loaded", "no whitelist.json: every role may take what its faction's arsenal offers");
			return true;
		}

		// Missing objects: see QM_Config.Load (skipEmptyObjects, LoadContainerContext.c:18-23)
		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.WHITELIST))
		{
			QM_Log.Error("Arsenal", "QM_Whitelist_Invalid", "whitelist.json is not valid JSON, no item rules apply");
			return false;
		}

		m_bUnclassifiedSet = false;
		string unclassified;
		if (context.ReadValue("unclassified", unclassified) && !unclassified.IsEmpty())
		{
			unclassified.ToLower();
			if (unclassified == UNCLASSIFIED_DENY || unclassified == UNCLASSIFIED_ALLOW)
			{
				m_sUnclassified = unclassified;
				m_bUnclassifiedSet = true;
			}
			else
				QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("unclassified '%1' is unknown, using '%2'", unclassified, m_sUnclassified));
		}

		array<string> ifak = {};
		if (context.ReadValue("medicalIfak", ifak))
		{
			m_IfakFromFile = new set<string>();
			foreach (string ifakPrefab : ifak)
			{
				if (!ifakPrefab.IsEmpty())
					m_IfakFromFile.Insert(QM_LoadoutApplier.ToGuid(ifakPrefab));
			}
		}

		// "everyone": one group added to every profile (for example the IFAK for all roles)
		QM_RuleGroup everyone;
		set<string> everyoneDeny = new set<string>();
		if (context.DoesObjectExist("everyone") && context.StartObject("everyone"))
		{
			everyone = ReadGroup(context, "everyone", "everyone", everyoneDeny);
			context.EndObject();
		}

		m_EveryoneAllow.Clear();
		m_EveryoneDeny.Clear();
		if (everyone)
		{
			foreach (string everyoneAllowed : everyone.m_Allow)
				m_EveryoneAllow.Insert(everyoneAllowed);
		}

		foreach (string everyoneDenied : everyoneDeny)
			m_EveryoneDeny.Insert(everyoneDenied);

		set<string> wanted = new set<string>();
		ReadFactionDefaults(context, wanted);

		array<ref QM_Role> roles = {};
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (provider)
			provider.GetRoles(roles);

		foreach (QM_Role role : roles)
		{
			if (!role.m_sWhitelist.IsEmpty())
				wanted.Insert(role.m_sWhitelist);
		}

		// arsenal.sidearmForAll: one pistol group added to every profile
		QM_RuleGroup sidearm;
		if (QM_Config.Get().m_bArsenalSidearmForAll)
		{
			sidearm = new QM_RuleGroup();
			sidearm.m_sName = "sidearmForAll";
			sidearm.m_aCategories.Insert("pistol");
		}

		// The default role catalog names a profile per role; a missing one is normal, not an error
		string missing;
		bool hasProfiles = context.DoesObjectExist("profiles") && context.StartObject("profiles");
		foreach (string id : wanted)
		{
			QM_RuleProfile profile;
			if (hasProfiles)
				profile = ReadProfile(context, id);

			// A role made as a copy (role manager): its own profile is the base profile read again under its ID
			string base = QM_ArsenalBrowser.Get().GetBase(id);
			if (!profile && hasProfiles && !base.IsEmpty())
			{
				profile = ReadProfile(context, base);
				if (profile)
					profile.m_sId = id;
			}

			if (profile)
			{
				if (everyone)
					profile.m_aGroups.Insert(everyone);

				if (sidearm)
					profile.m_aGroups.Insert(sidearm);

				foreach (string denied : everyoneDeny)
					profile.m_Deny.Insert(denied);

				m_mProfiles.Set(id, profile);
			}
			else
			{
				missing += " " + id;
			}
		}

		if (hasProfiles)
			context.EndObject();

		// The arsenal browser's rules (arsenal.json) on top of the file's
		QM_ArsenalBrowser.Get().FoldInto(m_mProfiles);

		string summary;
		foreach (string id, QM_RuleProfile profile : m_mProfiles)
			summary += string.Format(" %1(%2 groups%3, %4 denied, %5 max)", id, profile.m_aGroups.Count(), Ternary(profile.m_bDerivedAmmo, ", derived ammo"), profile.m_Deny.Count(), profile.CountMax());

		string defaults;
		foreach (string factionKey, string id : m_mFactionDefaults)
			defaults += string.Format(" %1=%2", factionKey, id);

		string ifakSource = "default";
		if (m_IfakFromFile)
			ifakSource = string.Format("%1 from medicalIfak", m_IfakFromFile.Count());

		string everyoneText = "none";
		if (everyone)
			everyoneText = string.Format("%1 categories, %2 allowed, %3 denied", everyone.m_aCategories.Count(), everyone.m_Allow.Count(), everyoneDeny.Count());

		QM_Log.Info("Arsenal", "QM_Whitelist_Loaded", string.Format("%1 profiles:%2; factionDefaults:%3; unclassified=%4; IFAK: %5; everyone: %6; sidearm for all: %8; named but not defined (faction default, else the full arsenal applies):%7",
			m_mProfiles.Count(), summary, defaults, m_sUnclassified, ifakSource, everyoneText, missing, sidearm != null));

		// Diagnosis: what the default profile allows, before any player spawns
		QM_RuleProfile surveyed = m_mProfiles.Get(m_mFactionDefaults.Get(ANY_FACTION));
		if (surveyed)
		{
			QM_Log.Info("Arsenal", "QM_Rules_Survey", string.Format("profile %1 (faction BWAR): %2", surveyed.m_sId, QM_ClientRules.Survey(surveyed, GetContext(), "BWAR")));
			string text = surveyed.Encode();
			QM_RuleProfile decoded = QM_RuleProfile.Decode(text);
			QM_Log.Info("Arsenal", "QM_Rules_Survey", string.Format("decoded (%1 characters, deny %2 vs %3, groups %4 vs %5): %6", text.Length(), surveyed.m_Deny.Count(), decoded.m_Deny.Count(), surveyed.m_aGroups.Count(), decoded.m_aGroups.Count(), QM_ClientRules.Survey(decoded, GetContext(), "BWAR")));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadFactionDefaults(notnull JsonLoadContext context, notnull set<string> wanted)
	{
		if (!context.DoesObjectExist("factionDefaults") || !context.StartObject("factionDefaults"))
			return;

		array<string> keys = {ANY_FACTION};
		array<Faction> factions = {};
		FactionManager factionManager = GetGame().GetFactionManager();
		if (factionManager)
			factionManager.GetFactionsList(factions);

		foreach (Faction faction : factions)
			keys.Insert(faction.GetFactionKey());

		foreach (string key : keys)
		{
			string id;
			if (context.ReadValue(key, id) && !id.IsEmpty())
			{
				m_mFactionDefaults.Set(key, id);
				wanted.Insert(id);
			}
		}

		context.EndObject();
	}

	//------------------------------------------------------------------------------------------------
	protected QM_RuleProfile ReadProfile(notnull JsonLoadContext context, string id)
	{
		if (!context.DoesObjectExist(id) || !context.StartObject(id))
			return null;

		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = id;

		// The group names of the design; a local list, no static table (CLAUDE.md rule 3)
		array<string> groups = {"primary", "secondary", "ammo", "attachments", "clothing", "equipment", "radio", "tools"};
		foreach (string name : groups)
		{
			// "ammo" may be the string "derived". DoesObjectExist on a key whose value is a string is the suspected cause of a
			// dedicated server crash (12/2026), so the string is read first and only "ammo" is ever read as a string.
			if (name == "ammo")
			{
				string text;
				if (context.ReadValue(name, text) && !text.IsEmpty())
				{
					text.ToLower();
					if (text == "derived")
						profile.m_bDerivedAmmo = true;
					else
						QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("profile '%1': \"ammo\" must be an object or \"derived\"", id));

					continue;
				}
			}

			if (!context.DoesObjectExist(name) || !context.StartObject(name))
				continue;

			QM_RuleGroup group = ReadGroup(context, id, name, profile.m_Deny);
			context.EndObject();
			if (group)
				profile.m_aGroups.Insert(group);
		}

		context.EndObject();
		return profile;
	}

	//------------------------------------------------------------------------------------------------
	protected QM_RuleGroup ReadGroup(notnull JsonLoadContext context, string profileId, string name, notnull set<string> deny)
	{
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = name;

		array<string> categories = {};
		context.ReadValue("categories", categories);
		foreach (string category : categories)
		{
			category.TrimInPlace();
			category.ToLower();
			// medical_medic is every medical item, the same as medical
			if (category == QM_ItemCategory.MEDICAL_MEDIC)
				category = QM_ItemCategory.MEDICAL;

			if (QM_ItemCategory.IsKnownInProfiles(category))
				group.m_aCategories.Insert(category);
			else
				QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("profile '%1', group '%2': unknown category '%3'", profileId, name, category));
		}

		array<string> prefabs = {};
		context.ReadValue("allow", prefabs);
		foreach (string prefab : prefabs)
		{
			if (!prefab.IsEmpty())
				group.m_Allow.Insert(QM_LoadoutApplier.ToGuid(prefab));
		}

		prefabs.Clear();
		context.ReadValue("deny", prefabs);
		foreach (string prefab : prefabs)
		{
			if (!prefab.IsEmpty())
				deny.Insert(QM_LoadoutApplier.ToGuid(prefab));
		}

		ReadMax(context, profileId, name, group.m_mMax);

		if (group.m_aCategories.IsEmpty() && group.m_Allow.IsEmpty())
		{
			if (!group.m_mMax.IsEmpty())
				QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("profile '%1', group '%2': \"max\" without categories or allow releases nothing", profileId, name));

			return null;
		}

		return group;
	}

	//------------------------------------------------------------------------------------------------
	//! "max": { "<prefab>": count } into prefab GUID -> count; counts below 0 are dropped with a warning
	static void ReadMax(notnull JsonLoadContext context, string profileId, string name, notnull map<string, int> outMax)
	{
		map<string, int> raw = new map<string, int>();
		if (!context.ReadValue("max", raw))
			return;

		foreach (string prefab, int max : raw)
		{
			if (prefab.IsEmpty())
				continue;

			if (max < 0)
			{
				QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("profile '%1', group '%2': max %3 for %4 is below 0", profileId, name, max, prefab));
				continue;
			}

			outMax.Set(QM_LoadoutApplier.ToGuid(prefab), max);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string Ternary(bool condition, string text)
	{
		if (condition)
			return text;

		return string.Empty;
	}
}
