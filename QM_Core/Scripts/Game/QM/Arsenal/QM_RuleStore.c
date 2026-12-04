//! One group of a whitelist profile: categories it releases, optionally narrowed to "allow", or derived ammo
class QM_RuleGroup
{
	string m_sName;

	//! "ammo": "derived" (magazines that fit an allowed weapon)
	bool m_bDerived;

	ref array<string> m_aCategories = {};

	//! Prefab GUIDs (QM_LoadoutApplier.ToGuid). With categories: only these prefabs of the categories; alone: these prefabs
	ref set<string> m_Allow = new set<string>();
}

//------------------------------------------------------------------------------------------------
//! A whitelist profile (design: whitelist.json). Allowed is the union of its groups; "deny" wins over everything.
class QM_RuleProfile
{
	string m_sId;
	ref array<ref QM_RuleGroup> m_aGroups = {};
	ref set<string> m_Deny = new set<string>();
	bool m_bDerivedAmmo;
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

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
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
	QM_RuleProfile FindProfile(string id)
	{
		if (id.IsEmpty())
			return null;

		return m_mProfiles.Get(id);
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
	protected void Load()
	{
		if (!FileIO.FileExists(QM_Paths.WHITELIST))
		{
			QM_Log.Info("Arsenal", "QM_Whitelist_Loaded", "no whitelist.json: every role may take what its faction's arsenal offers");
			return;
		}

		// Missing objects: see QM_Config.Load (skipEmptyObjects, LoadContainerContext.c:18-23)
		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.WHITELIST))
		{
			QM_Log.Error("Arsenal", "QM_Whitelist_Invalid", "whitelist.json is not valid JSON, no item rules apply");
			return;
		}

		string unclassified;
		if (context.ReadValue("unclassified", unclassified) && !unclassified.IsEmpty())
		{
			unclassified.ToLower();
			if (unclassified == UNCLASSIFIED_DENY || unclassified == UNCLASSIFIED_ALLOW)
				m_sUnclassified = unclassified;
			else
				QM_Log.Warn("Arsenal", "QM_Whitelist_Invalid", string.Format("unclassified '%1' is unknown, using '%2'", unclassified, m_sUnclassified));
		}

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

		// The default role catalog names a profile per role; a missing one is normal, not an error
		string missing;
		bool hasProfiles = context.DoesObjectExist("profiles") && context.StartObject("profiles");
		foreach (string id : wanted)
		{
			QM_RuleProfile profile;
			if (hasProfiles)
				profile = ReadProfile(context, id);

			if (profile)
				m_mProfiles.Set(id, profile);
			else
				missing += " " + id;
		}

		if (hasProfiles)
			context.EndObject();

		string summary;
		foreach (string id, QM_RuleProfile profile : m_mProfiles)
			summary += string.Format(" %1(%2 groups%3, %4 denied)", id, profile.m_aGroups.Count(), Ternary(profile.m_bDerivedAmmo, ", derived ammo"), profile.m_Deny.Count());

		string defaults;
		foreach (string factionKey, string id : m_mFactionDefaults)
			defaults += string.Format(" %1=%2", factionKey, id);

		QM_Log.Info("Arsenal", "QM_Whitelist_Loaded", string.Format("%1 profiles:%2; factionDefaults:%3; unclassified=%4; named but not defined (faction arsenal applies):%5",
			m_mProfiles.Count(), summary, defaults, m_sUnclassified, missing));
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
			if (QM_ItemCategory.IsKnown(category))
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

		if (group.m_aCategories.IsEmpty() && group.m_Allow.IsEmpty())
			return null;

		return group;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Ternary(bool condition, string text)
	{
		if (condition)
			return text;

		return string.Empty;
	}
}
