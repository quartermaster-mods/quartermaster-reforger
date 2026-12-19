//! Arsenal browser in the Game Master (design: Arsenal browser, 1.9.1). The admin switches items of the modset on or
//! off per faction and target ("everyone" or one whitelist profile), sorted by mod and crate category. The browser
//! writes its own file, arsenal.json, and never rewrites the hand-written whitelist.json; QM lays it over the
//! whitelist when the rules load (QM_RuleStore.Load -> FoldInto):
//! - on for everyone: the item goes into the crate (below); the profiles still decide by their categories, so a role
//!   limit wins (Ben, 10 December 2026). On for a profile: the prefab joins an allow list of that profile and leaves
//!   its deny, so it overrides the profile's categories.
//! - off for everyone: deny in every profile, and for players without a profile (QM_RuleContext.m_NoProfileDeny);
//!   off for a profile: deny in that profile. A profile's own on wins over off for everyone.
//! - "base" (role manager, 1.9.1): a role made as a copy gets its own profile, which reads the whitelist.json profile
//!   named by base again under its own ID (QM_RuleStore.Load); whitelist.json stays untouched.
//! - on in the view of faction F for an item F's catalog does not list: the prefab goes into F's extra items
//!   (QM_ExtraItems, with its matching ammo), so F's crates show it.
//!
//!   { "everyone": { "allow": [prefab], "deny": [prefab] },
//!     "profiles": [ { "id": "rifleman", "allow": [prefab], "deny": [prefab] },
//!                   { "id": "rifleman_2", "base": "rifleman", "allow": [prefab] } ],
//!     "extraItems": [ { "faction": "BWAR", "items": [prefab] } ] }
//!
//! The item list comes from the arsenal catalogs (QM_ItemDatabase, catalogued items); the mod of an item from the
//! prefab itself (BaseContainer.GetSourceAddons through SCR_AddonTool.GetResourceLastAddon, SCR_AddonTools.c:25-71).
//! Server and client build the same list, the server sends states keyed by prefab GUID.
class QM_ArsenalBrowser
{
	static const string EVERYONE = "*";

	static const int ACTION_TARGETS = 0;
	static const int ACTION_SUMMARY = 1;
	static const int ACTION_STATES = 2;
	static const int ACTION_SET = 3;
	//! Why a switched-on item is still off (STATE_BLOCKED); arg: the item's GUID
	static const int ACTION_WHY = 4;
	//! Release the arsenal (Ben, 10 December 2026): arg = RELEASE_*, factionKey = the chosen faction
	static const int ACTION_RELEASE = 5;
	//! Review page (design: Arsenal rights, review page; 18 December 2026): switches are staged, not saved. REVIEW lists
	//! what would change, CONFIRM saves arsenal.json and sends the rules once, DISCARD drops the staged switches.
	static const int ACTION_REVIEW = 6;
	static const int ACTION_CONFIRM = 7;
	static const int ACTION_DISCARD = 8;
	//! Counts per faction of one mod (view Mod > Faction, Ben 19 December 2026); arg: the mod ID, no faction needed
	static const int ACTION_SUMMARY_MOD = 9;
	//! Lines of the review text per target; the rest is counted (rule 11)
	protected static const int REVIEW_MODS = 6;

	static const string RELEASE_ALL = "all";
	static const string RELEASE_SIDE = "side";
	static const string RELEASE_FACTION = "faction";

	//! Requested states (ACTION_SET)
	static const string SET_ON = "1";
	static const string SET_OFF = "0";
	static const string SET_DEFAULT = "-";

	//! Item states in the answer: on or off, by a browser rule (explicit) or by the whitelist and catalogs
	static const string STATE_ON = "e";
	static const string STATE_ON_DEFAULT = "d";
	static const string STATE_OFF = "x";
	static const string STATE_OFF_DEFAULT = "o";
	//! Switched on by the browser, but still off: a stronger rule wins (deny of a parent prefab in whitelist.json,
	//! arsenal.medicalKits false) or the crate does not list it yet
	static const string STATE_BLOCKED = "b";
	//! Switched on for a profile, but this faction's crates do not have it (profile rules hold for every faction,
	//! extra items are per faction): switching it on again adds it to this faction's crate
	static const string STATE_MISSING = "m";
	//! Staged switches, not saved yet: on, off, back to default (review page)
	static const string STATE_STAGED_ON = "S";
	static const string STATE_STAGED_OFF = "s";
	static const string STATE_STAGED_DEFAULT = "r";

	protected static ref QM_ArsenalBrowser s_Instance;
	//! prefab -> mod ID, on every machine
	protected static ref map<ResourceName, string> s_mMods;
	//! GUID -> prefab of the catalogued items (server)
	protected static ref map<string, ResourceName> s_mByGuid;

	//! prefab -> 1 on, -1 off
	protected ref map<string, int> m_mEveryone = new map<string, int>();
	//! profile ID -> (prefab -> 1 on, -1 off)
	protected ref map<string, ref map<string, int>> m_mProfiles = new map<string, ref map<string, int>>();
	//! profile ID -> whitelist.json profile it copies (role manager)
	protected ref map<string, string> m_mBase = new map<string, string>();
	//! faction key -> prefabs added to its crates
	protected ref map<string, ref set<string>> m_mExtra = new map<string, ref set<string>>();
	protected bool m_bBackupWritten;
	//! Changes since the last save: saving arsenal.json and sending the rules to every player waits until no change
	//! came for COMMIT_DELAY_MS, so a row of quick R/V presses costs one save (dev server, 10 December 2026: one save
	//! and rule push per press gave server frames of 50 to 72 ms)
	protected static const int COMMIT_DELAY_MS = 1000;
	protected int m_iPendingChanges;
	//! Profiles whose own rules the last switch for everyone cleared (log and notice)
	protected ref array<string> m_aLastCleared = {};
	//! The saved state (arsenal.json as it is) while switches are staged; null: nothing staged. The live rules stay
	//! those of the file until the Game Master confirms on the review page.
	protected ref QM_ArsenalBrowser m_Committed;
	//! GUIDs of the IFAK, set on the settings page (QM_IfakItemsEditorAttribute, Ben 18 December 2026): the medical
	//! items roles with medical_ifak (every role but the medic) may take; medical_medic takes all. Saved as
	//! "medicalIfak" in arsenal.json, over whitelist.json. null: arsenal.json has none
	protected ref set<string> m_Ifak;

	//------------------------------------------------------------------------------------------------
	//! Server: loads arsenal.json on first use
	static QM_ArsenalBrowser Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_ArsenalBrowser();
			s_Instance.Load();
		}

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: reads the file again (QM_ConfigReload)
	static void ReloadFile()
	{
		s_Instance = null;
		Get();
	}

	//================================================================================================
	// Item list, the same on server and client
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected static bool s_bBrokenLogged;

	//------------------------------------------------------------------------------------------------
	//! The mod an item comes from: the first addon that has the prefab (SCR_AddonTool.GetResourceAddons,
	//! SCR_AddonTools.c:25-56, in load order). The last addon was used until 1.9.6, which put items under mods that
	//! only change them (Ben, 10 December 2026). Empty if the engine cannot say.
	static string ModOf(ResourceName prefab)
	{
		if (!s_mMods)
			s_mMods = new map<ResourceName, string>();

		string mod;
		if (s_mMods.Find(prefab, mod))
			return mod;

		// The list holds the addons of the parent prefabs too (a BW magazine: ArmaReforger > BWModReforger) and the
		// mods that change the prefab (a vanilla box: ArmaReforger > GRSDevFramework > SHSModularFramework). The
		// item comes from the first addon whose file system has the prefab's file itself.
		array<string> addons = SCR_AddonTool.GetResourceAddons(prefab);
		string path = prefab.GetPath();
		foreach (string addon : addons)
		{
			if (!path.IsEmpty() && FileIO.FileExists("$" + addon + ":" + path))
			{
				mod = addon;
				break;
			}
		}

		if (mod.IsEmpty() && !addons.IsEmpty())
			mod = addons[addons.Count() - 1];

		s_mMods.Set(prefab, mod);
		return mod;
	}

	//------------------------------------------------------------------------------------------------
	//! Self-test: items whose first and last addon differ (changed by another mod), with up to three examples
	static string DescribeOrigins()
	{
		array<ResourceName> items = {};
		GetItems(items);
		int changed;
		string examples;
		foreach (ResourceName prefab : items)
		{
			array<string> addons = SCR_AddonTool.GetResourceAddons(prefab);
			if (addons.Count() < 2)
				continue;

			changed++;
			// Examples where the parent's addon comes first, so the file check decides
			if (ModOf(prefab) != addons[0] && changed <= 2000 && examples.Length() < 600)
				examples += " " + FilePath.StripPath(prefab) + " [" + SCR_StringHelper.Join(" > ", addons) + " => " + ModOf(prefab) + "]";
		}

		return string.Format("%1 of %2 items changed by a later mod;", changed, items.Count()) + examples;
	}

	//------------------------------------------------------------------------------------------------
	//! The title of a loaded mod by its ID (GameProject.GetAddonTitle), else the ID
	static string ModTitle(string modId)
	{
		if (modId.IsEmpty())
			return QM_Text.Get("QM_Browser_OtherMods");

		array<string> guids = {};
		GameProject.GetLoadedAddons(guids);
		foreach (string guid : guids)
		{
			if (GameProject.GetAddonID(guid) != modId)
				continue;

			string title = GameProject.GetAddonTitle(guid);
			if (!title.IsEmpty())
				return title;
		}

		return modId;
	}

	//------------------------------------------------------------------------------------------------
	//! Every catalogued item, sorted by mod, crate group and prefab path. Catalogue entries whose prefab does not load
	//! (a mod's catalog points to a file it does not ship) are left out: the engine names no addon for them, because
	//! BaseContainerTools.LoadContainer fails in SCR_AddonTool.GetResourceAddons (SCR_AddonTools.c:25-56).
	static void GetItems(notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Clear();
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		array<string> keys = {};
		map<string, ResourceName> byKey = new map<string, ResourceName>();
		array<string> broken = {};
		foreach (QM_ItemInfo info : items)
		{
			if (!info.m_bCatalogued)
				continue;

			string mod = ModOf(info.m_sPrefab);
			if (mod.IsEmpty())
			{
				broken.Insert(FilePath.StripPath(info.m_sPrefab));
				continue;
			}

			string key = string.Format("%1|%2|%3", mod, QM_ArsenalFilter.GroupOf(info.m_sPrefab), info.m_sPrefab);
			keys.Insert(key);
			byKey.Set(key, info.m_sPrefab);
		}

		keys.Sort();
		foreach (string key : keys)
			outPrefabs.Insert(byKey.Get(key));

		if (!broken.IsEmpty() && !s_bBrokenLogged)
		{
			s_bBrokenLogged = true;
			QM_Log.Info("Arsenal", "QM_Browser_Broken", string.Format("%1 catalogue entries left out, their prefab does not load (a mod's catalog points to a missing file): %2", broken.Count(), SCR_StringHelper.Join(", ", broken)));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Does faction F's crate list the item (its catalog, extra items included, or a general catalog)?
	static bool IsInCrate(ResourceName prefab, string factionKey)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		if (!info || !info.m_bCatalogued)
			return false;

		return info.m_aFactions.IsEmpty() || info.m_aFactions.Contains(factionKey);
	}

	//================================================================================================
	// File
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		if (!FileIO.FileExists(QM_Paths.ARSENAL))
			return;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.ARSENAL))
		{
			QM_Log.Error("Arsenal", "QM_Config_Invalid", "arsenal.json is not valid JSON, the arsenal browser rules do not apply");
			return;
		}

		if (context.DoesObjectExist("everyone") && context.StartObject("everyone"))
		{
			ReadRules(context, m_mEveryone);
			context.EndObject();
		}

		int count;
		if (context.StartArray("profiles", count))
		{
			for (int i = 0; i < count; i++)
			{
				if (!context.StartObject())
					break;

				string id;
				string base;
				context.ReadValue("id", id);
				context.ReadValue("base", base);
				map<string, int> rules = new map<string, int>();
				ReadRules(context, rules);
				context.EndObject();
				if (id.IsEmpty())
					continue;

				m_mProfiles.Set(id, rules);
				if (!base.IsEmpty() && base != id)
					m_mBase.Set(id, base);
			}

			context.EndArray();
		}

		if (context.StartArray("extraItems", count))
		{
			for (int i = 0; i < count; i++)
			{
				if (!context.StartObject())
					break;

				string faction;
				array<string> prefabs = {};
				context.ReadValue("faction", faction);
				context.ReadValue("items", prefabs);
				context.EndObject();
				if (faction.IsEmpty())
					continue;

				set<string> extra = new set<string>();
				foreach (string prefab : prefabs)
				{
					if (!prefab.IsEmpty())
						extra.Insert(prefab);
				}

				m_mExtra.Set(faction, extra);
			}

			context.EndArray();
		}

		array<string> ifak = {};
		if (context.ReadValue("medicalIfak", ifak) && ifak)
		{
			m_Ifak = new set<string>();
			foreach (string ifakPrefab : ifak)
			{
				if (!ifakPrefab.IsEmpty())
					m_Ifak.Insert(QM_LoadoutApplier.ToGuid(ifakPrefab));
			}
		}

		QM_Log.Info("Arsenal", "QM_Browser_Loaded", string.Format("arsenal.json: %1 rules for everyone, %2 profiles, extra items for %3 factions", m_mEveryone.Count(), m_mProfiles.Count(), m_mExtra.Count()));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadRules(notnull JsonLoadContext context, notnull map<string, int> outRules)
	{
		array<string> prefabs = {};
		context.ReadValue("allow", prefabs);
		foreach (string prefab : prefabs)
		{
			if (!prefab.IsEmpty())
				outRules.Set(prefab, 1);
		}

		prefabs.Clear();
		context.ReadValue("deny", prefabs);
		foreach (string prefab : prefabs)
		{
			if (!prefab.IsEmpty())
				outRules.Set(prefab, -1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Writes arsenal.json; the first save of a mission keeps the previous file as arsenal.json.bak
	protected bool Save()
	{
		if (!QM_Paths.EnsureDirectory())
			return false;

		if (!m_bBackupWritten && FileIO.FileExists(QM_Paths.ARSENAL))
		{
			string backup = QM_Paths.ARSENAL + ".bak";
			FileIO.DeleteFile(backup);
			FileIO.CopyFile(QM_Paths.ARSENAL, backup);
			m_bBackupWritten = true;
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.StartObject("everyone");
		WriteRules(context, m_mEveryone);
		context.EndObject();

		array<string> ids = {};
		foreach (string id, map<string, int> rules : m_mProfiles)
		{
			if (!rules.IsEmpty() || m_mBase.Contains(id))
				ids.Insert(id);
		}

		ids.Sort();
		int count = ids.Count();
		context.StartArray("profiles", count);
		foreach (string profileId : ids)
		{
			context.StartObject();
			context.WriteValue("id", profileId);
			string baseId = m_mBase.Get(profileId);
			if (!baseId.IsEmpty())
				context.WriteValue("base", baseId);

			WriteRules(context, m_mProfiles.Get(profileId));
			context.EndObject();
		}

		context.EndArray();

		array<string> factions = {};
		foreach (string factionKey, set<string> extra : m_mExtra)
		{
			if (!extra.IsEmpty())
				factions.Insert(factionKey);
		}

		factions.Sort();
		count = factions.Count();
		context.StartArray("extraItems", count);
		foreach (string key : factions)
		{
			context.StartObject();
			context.WriteValue("faction", key);
			array<string> items = {};
			foreach (string prefab : m_mExtra.Get(key))
				items.Insert(prefab);

			items.Sort();
			context.WriteValue("items", items);
			context.EndObject();
		}

		context.EndArray();
		if (m_Ifak)
		{
			// Full resource names where the item is loaded, so the file stays readable
			BuildGuidMap();
			array<string> ifakItems = {};
			foreach (string guid : m_Ifak)
			{
				ResourceName ifakPrefab = s_mByGuid.Get(guid);
				if (ifakPrefab.IsEmpty())
					ifakPrefab = "{" + guid + "}";

				ifakItems.Insert(ifakPrefab);
			}

			ifakItems.Sort();
			context.WriteValue("medicalIfak", ifakItems);
		}

		return context.SaveToFile(QM_Paths.ARSENAL);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WriteRules(notnull PrettyJsonSaveContext context, notnull map<string, int> rules)
	{
		array<string> allow = {};
		array<string> deny = {};
		foreach (string prefab, int state : rules)
		{
			if (state > 0)
				allow.Insert(prefab);
			else
				deny.Insert(prefab);
		}

		allow.Sort();
		deny.Sort();
		context.WriteValue("allow", allow);
		context.WriteValue("deny", deny);
	}

	//================================================================================================
	// Rules
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Server: lays the browser rules over the profiles of whitelist.json (QM_RuleStore.Load)
	void FoldInto(notnull map<string, ref QM_RuleProfile> profiles)
	{
		if (m_mEveryone.IsEmpty() && m_mProfiles.IsEmpty())
			return;

		foreach (string id, QM_RuleProfile profile : profiles)
		{
			map<string, int> own = m_mProfiles.Get(id);
			QM_RuleGroup group = new QM_RuleGroup();
			group.m_sName = "arsenalBrowser";

			// Everyone holds for every role below it (cascade, Ben, 10 December 2026): on releases the item over the
			// role's categories, off denies it; a role's own rule for the item wins
			foreach (string prefab, int state : m_mEveryone)
			{
				if (own && own.Contains(prefab))
					continue;

				Fold(profile, group, prefab, state);
			}

			if (own)
			{
				foreach (string ownPrefab, int ownState : own)
					Fold(profile, group, ownPrefab, ownState);
			}

			if (!group.m_Allow.IsEmpty())
				profile.m_aGroups.Insert(group);
		}

		foreach (string unknown, map<string, int> rules : m_mProfiles)
		{
			if (!profiles.Contains(unknown) && !rules.IsEmpty() && !m_mBase.Contains(unknown))
				QM_Log.Warn("Arsenal", "QM_Browser_Loaded", string.Format("arsenal.json names profile '%1', whitelist.json does not define it; its rules do not apply", unknown));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void Fold(notnull QM_RuleProfile profile, notnull QM_RuleGroup group, string prefab, int state)
	{
		string guid = QM_LoadoutApplier.ToGuid(prefab);
		if (state > 0)
		{
			group.m_Allow.Insert(guid);
			profile.m_Deny.RemoveItem(guid);
		}
		else
		{
			profile.m_Deny.Insert(guid);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: GUIDs switched off for everyone, for players without a profile (QM_RuleStore.GetContext)
	void GetEveryoneDeny(notnull set<string> outGuids)
	{
		foreach (string prefab, int state : m_mEveryone)
		{
			if (state < 0)
				outGuids.Insert(QM_LoadoutApplier.ToGuid(prefab));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: GUIDs switched on for everyone, for players without a profile (QM_RuleStore.GetContext)
	void GetEveryoneAllow(notnull set<string> outGuids)
	{
		foreach (string prefab, int state : m_mEveryone)
		{
			if (state > 0)
				outGuids.Insert(QM_LoadoutApplier.ToGuid(prefab));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the whitelist.json profile the profile copies (role manager), empty if none
	string GetBase(string profileId)
	{
		return m_mBase.Get(profileId);
	}

	//------------------------------------------------------------------------------------------------
	//! Role manager: the profile toId becomes an own copy of fromId: it copies fromId's whitelist.json profile (its
	//! base, if fromId is a copy itself) and fromId's own rules. Writes arsenal.json. \return false if not written
	bool CopyProfile(string fromId, string toId)
	{
		if (fromId.IsEmpty() || toId.IsEmpty() || fromId == toId)
			return false;

		string base = m_mBase.Get(fromId);
		if (base.IsEmpty())
			base = fromId;

		m_mBase.Set(toId, base);
		map<string, int> copy = new map<string, int>();
		map<string, int> source = m_mProfiles.Get(fromId);
		if (source)
		{
			foreach (string prefab, int state : source)
				copy.Set(prefab, state);
		}

		m_mProfiles.Set(toId, copy);
		return Save();
	}

	//------------------------------------------------------------------------------------------------
	//! Role manager: a deleted role's own profile goes. Writes arsenal.json if it had one. \return false if not written
	bool RemoveProfile(string profileId)
	{
		if (!m_mProfiles.Contains(profileId) && !m_mBase.Contains(profileId))
			return true;

		m_mProfiles.Remove(profileId);
		m_mBase.Remove(profileId);
		return Save();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the extra item spec lines of the browser, "faction|prefab" (QM_ExtraItems.LoadSpec)
	string GetExtraSpec()
	{
		string spec;
		foreach (string factionKey, set<string> extra : m_mExtra)
		{
			foreach (string prefab : extra)
				spec += factionKey + "|" + prefab + "\n";
		}

		return spec;
	}

	//------------------------------------------------------------------------------------------------
	protected int RuleOf(string target, string prefab)
	{
		map<string, int> rules = m_mEveryone;
		if (target != EVERYONE)
			rules = m_mProfiles.Get(target);

		if (!rules)
			return 0;

		return rules.Get(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the state the browser shows for one item (STATE_*)
	//! The item is on for the counts: on, on by default, or switched on and staged (review 19 December 2026: the
	//! counts left staged switches out, so "all" on a mod sent "on" again and again)
	static bool CountsOn(string state)
	{
		return state == STATE_ON || state == STATE_ON_DEFAULT || state == STATE_STAGED_ON;
	}

	//------------------------------------------------------------------------------------------------
	//! The item carries an on switch, also when it is blocked, not in the crate yet or only staged; "all" switches off
	//! once every item counts here
	static bool CountsSwitchedOn(string state)
	{
		return state == STATE_ON || state == STATE_BLOCKED || state == STATE_MISSING || state == STATE_STAGED_ON;
	}

	//------------------------------------------------------------------------------------------------
	string StateOf(ResourceName prefab, string factionKey, string target)
	{
		int rule = RuleOf(target, prefab);
		if (m_Committed && m_Committed.RuleOf(target, prefab) != rule)
		{
			if (rule > 0)
				return STATE_STAGED_ON;

			if (rule < 0)
				return STATE_STAGED_OFF;

			return STATE_STAGED_DEFAULT;
		}

		bool inCrate = IsInCrate(prefab, factionKey);
		bool on;
		// The rule engine decides for every target, everyone included (a player without a profile), so an off on a
		// parent prefab shows here as it acts in the crate (stage 2, 11 December 2026)
		QM_RuleProfile profile;
		if (target != EVERYONE)
			profile = QM_RuleStore.Get().FindProfile(target);

		string reason;
		on = inCrate && QM_RuleEngine.Evaluate(profile, QM_RuleStore.Get().GetContext(), prefab, reason, factionKey);

		if (on)
		{
			if (rule != 0)
				return STATE_ON;

			return STATE_ON_DEFAULT;
		}

		if (rule > 0 && !inCrate)
			return STATE_MISSING;

		if (rule > 0)
			return STATE_BLOCKED;

		if (rule != 0)
			return STATE_OFF;

		return STATE_OFF_DEFAULT;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets the rule of the prefabs for the target and keeps faction F's extra items in step (no save)
	void SetRules(notnull array<ResourceName> prefabs, string factionKey, string target, string state)
	{
		map<string, int> rules = m_mEveryone;
		if (target != EVERYONE)
		{
			rules = m_mProfiles.Get(target);
			if (!rules)
			{
				rules = new map<string, int>();
				m_mProfiles.Set(target, rules);
			}
		}

		set<string> extra = m_mExtra.Get(factionKey);
		if (!extra)
		{
			extra = new set<string>();
			m_mExtra.Set(factionKey, extra);
		}

		// A switch for everyone clears the roles' own rules for the switched items, unless the admin keeps them
		// (arsenal.preserveRoleOverrides); the rest of a role's settings stays
		m_aLastCleared.Clear();
		if (target == EVERYONE && state != SET_DEFAULT && !QM_Config.Get().m_bArsenalPreserveRoleOverrides)
		{
			foreach (string profileId, map<string, int> profileRules : m_mProfiles)
			{
				bool cleared;
				foreach (ResourceName switched : prefabs)
				{
					if (profileRules.Contains(switched))
					{
						profileRules.Remove(switched);
						cleared = true;
					}
				}

				if (cleared)
					m_aLastCleared.Insert(profileId);
			}
		}

		foreach (ResourceName prefab : prefabs)
		{
			if (state == SET_ON)
			{
				rules.Set(prefab, 1);
				if (!IsInCrate(prefab, factionKey))
					extra.Insert(prefab);
			}
			else if (state == SET_OFF)
			{
				rules.Set(prefab, -1);
				// Off for everyone takes the browser's own extra item out of the crate again
				if (target == EVERYONE)
					extra.RemoveItem(prefab);
			}
			else
			{
				// Default: back to the whitelist and the catalogs, the browser's extra item too unless a rule still
				// switches it on
				rules.Remove(prefab);
				if (!HasOnRule(prefab))
					extra.RemoveItem(prefab);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasOnRule(string prefab)
	{
		if (m_mEveryone.Get(prefab) > 0)
			return true;

		foreach (string id, map<string, int> rules : m_mProfiles)
		{
			if (rules.Get(prefab) > 0)
				return true;
		}

		return false;
	}

	//================================================================================================
	// Requests of the Game Master (QM_PlayerController.QM_RequestArsenal)
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Server: one request of the browser dialog. gm.settingsAccess decides who may (QM_Config.MayUseSettings).
	//! \param arg ACTION_STATES: the mod ID; ACTION_SUMMARY: unused (counts per mod of factionKey); ACTION_SET: "mod\nstate\nGUID,GUID,..."; ACTION_WHY: GUID
	static void Handle_S(int playerId, int action, string factionKey, string target, string arg)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		if (!QM_Config.Get().MayUseSettings(playerId))
		{
			QM_Log.Warn("Arsenal", "QM_Gm_NotAllowed", string.Format("player %1 used the arsenal browser, gm.settingsAccess '%2' does not allow it", playerId, QM_Config.Get().m_sGmSettingsAccess));
			controller.QM_Notify("QM_Gm_NotAllowed");
			return;
		}

		if (target.IsEmpty())
			target = EVERYONE;

		// Without a faction no crate can be shown or changed; the review actions and ACTION_SUMMARY_MOD (counts for
		// every faction) need none
		if (action != ACTION_TARGETS && action < ACTION_REVIEW && (factionKey.IsEmpty() || !GetGame().GetFactionManager().GetFactionByKey(factionKey)))
		{
			QM_Log.Warn("Arsenal", "QM_Browser_Changed", string.Format("player %1 sent arsenal browser action %2 without a known faction ('%3'); ignored", playerId, action, factionKey));
			return;
		}

		switch (action)
		{
			case ACTION_TARGETS:
			{
				controller.QM_SendArsenal(ACTION_TARGETS, QM_RuleStore.Get().GetProfileIdList());
				return;
			}

			case ACTION_SUMMARY:
			{
				controller.QM_SendArsenal(ACTION_SUMMARY, Get().Summary(target, factionKey));
				return;
			}

			case ACTION_SUMMARY_MOD:
			{
				controller.QM_SendArsenal(ACTION_SUMMARY_MOD, Get().SummaryOfMod(target, arg));
				return;
			}

			case ACTION_WHY:
			{
				controller.QM_SendArsenal(ACTION_WHY, arg + "\n" + Get().WhyOff(factionKey, target, arg));
				return;
			}

			case ACTION_STATES:
			{
				controller.QM_SendArsenal(ACTION_STATES, Get().States(factionKey, target, arg));
				return;
			}

			case ACTION_RELEASE:
			{
				Get().Release_S(playerId, factionKey, arg);
				return;
			}

			case ACTION_REVIEW:
			{
				string review;
				Get().Diff(review);
				controller.QM_SendArsenal(ACTION_REVIEW, review);
				return;
			}

			case ACTION_CONFIRM:
			{
				Get().Confirm_S(playerId);
				return;
			}

			case ACTION_DISCARD:
			{
				string droppedText;
				int dropped = Get().Diff(droppedText);
				// The file holds the saved state: reading it again drops the staged switches
				ReloadFile();
				QM_Log.Info("Arsenal", "QM_Browser_Discarded", string.Format("player %1 (%2) discarded %3 staged arsenal switches", playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), dropped));
				controller.QM_Notify("QM_Review_Discarded", dropped.ToString());
				return;
			}

			case ACTION_SET:
			{
				array<string> parts = {};
				arg.Split("\n", parts, false);
				if (parts.Count() < 3)
					return;

				Get().Set_S(playerId, factionKey, target, parts[1], parts[2]);
				controller.QM_SendArsenal(ACTION_SUMMARY, Get().Summary(target, factionKey));
				controller.QM_SendArsenal(ACTION_STATES, Get().States(factionKey, target, parts[0]));
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The factions a release covers: every faction, the chosen faction and the factions friendly to it
	//! (Faction.IsFactionFriendly, generated/Faction/Faction.c:16), or the chosen faction alone
	static void FactionsOf(string scope, string factionKey, notnull array<string> outKeys)
	{
		outKeys.Clear();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return;

		Faction chosen = factionManager.GetFactionByKey(factionKey);
		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			bool inScope = scope == RELEASE_ALL || faction == chosen;
			if (!inScope && scope == RELEASE_SIDE && chosen)
				inScope = chosen.IsFactionFriendly(faction);

			if (inScope)
				outKeys.Insert(faction.GetFactionKey());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: releases the arsenal for a scope (Ben, 10 December 2026). Every item in the crates of the scope's
	//! factions (every catalogued item for RELEASE_ALL) is switched on for everyone and loses the browser's role
	//! overrides (design: Arsenal rights, cascade). Extra items stay. Roles still follow the categories of
	//! whitelist.json until the cascade of the next feature release shows them in the browser.
	protected void Release_S(int playerId, string factionKey, string scope)
	{
		if (scope != RELEASE_ALL && scope != RELEASE_SIDE && scope != RELEASE_FACTION)
			return;

		int start = System.GetTickCount();
		array<string> keys = {};
		FactionsOf(scope, factionKey, keys);
		array<ResourceName> items = {};
		GetItems(items);
		int released, cleared;
		foreach (ResourceName prefab : items)
		{
			bool inScope = scope == RELEASE_ALL;
			foreach (string key : keys)
			{
				if (inScope)
					break;

				inScope = IsInCrate(prefab, key);
			}

			if (!inScope)
				continue;

			m_mEveryone.Set(prefab, 1);
			released++;
			foreach (string id, map<string, int> rules : m_mProfiles)
			{
				if (rules.Contains(prefab))
				{
					rules.Remove(prefab);
					cleared++;
				}
			}
		}

		QM_RuleStore.ReloadFile();
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.QM_SetExtraItems_S(QM_ExtraItems.LoadSpec());

		// At once, one change: no quiet time needed
		GetGame().GetCallqueue().Remove(Commit_S);
		m_iPendingChanges++;
		Commit_S();

		string factionList = SCR_StringHelper.Join(", ", keys);
		QM_Log.Info("Arsenal", "QM_Browser_Released", string.Format("player %1 (%2) released the arsenal (%3, factions %4): %5 items on for everyone, %6 role overrides cleared (%7 ms)",
			playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), scope, factionList, released, cleared, System.GetTickCount() - start));

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (controller)
			controller.QM_Notify("QM_Release_Done", released.ToString(), factionList);
	}

	//------------------------------------------------------------------------------------------------
	protected void Set_S(int playerId, string factionKey, string target, string state, string guidList)
	{
		if (state != SET_ON && state != SET_OFF && state != SET_DEFAULT)
			return;

		BuildGuidMap();
		array<string> guids = {};
		guidList.Split(",", guids, true);
		array<ResourceName> prefabs = {};
		foreach (string guid : guids)
		{
			ResourceName prefab = s_mByGuid.Get(guid);
			if (!prefab.IsEmpty())
				prefabs.Insert(prefab);
		}

		if (prefabs.IsEmpty())
			return;

		int start = System.GetTickCount();
		// Staged (review page): the saved state is kept for the comparison; nothing is saved or sent until the Game
		// Master confirms. Replaces the 1 s quiet time against change spam.
		if (!m_Committed)
		{
			m_Committed = new QM_ArsenalBrowser();
			m_Committed.Load();
		}

		SetRules(prefabs, factionKey, target, state);
		m_iPendingChanges++;

		if (!m_aLastCleared.IsEmpty())
		{
			string cleared;
			foreach (int i, string profileId : m_aLastCleared)
			{
				if (i > 0)
					cleared += ", ";

				cleared += profileId;
			}

			QM_Log.Info("Arsenal", "QM_Browser_OverridesCleared", "switch for everyone reset the own rules of these roles for the switched items: " + cleared);
		}

		string first = FilePath.StripPath(prefabs[0]);
		QM_Log.Info("Arsenal", "QM_Browser_Changed", string.Format("player %1 (%2) set %3 items (%4 ...) to '%5' for %6 in faction %7 (%8 ms), staged until the review page confirms",
			playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), prefabs.Count(), first, state, target, factionKey, System.GetTickCount() - start));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: switches the prefabs on for everyone, as "On for everyone" in the selection: in the crates of each
	//! faction whose catalog lists the item, over a deny on a parent prefab (nearest rule wins). Used by the base kit
	//! toggles (kits.map, kits.compass, kits.radio). Items already on are left alone. \return how many were switched on
	int AllowForEveryone_S(notnull array<ResourceName> prefabs, int playerId, string reason)
	{
		int switched;
		QM_ItemDatabase database = QM_ItemDatabase.Get();
		foreach (ResourceName prefab : prefabs)
		{
			if (prefab.IsEmpty() || m_mEveryone.Get(prefab) == 1)
				continue;

			array<ResourceName> one = {prefab};
			QM_ItemInfo info = database.FindOrClassify(prefab);
			if (info && !info.m_aFactions.IsEmpty())
			{
				foreach (string factionKey : info.m_aFactions)
					SetRules(one, factionKey, EVERYONE, SET_ON);
			}
			else
			{
				m_mEveryone.Set(prefab, 1);
			}

			switched++;
		}

		if (switched == 0)
			return 0;

		QM_RuleStore.ReloadFile();
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.QM_SetExtraItems_S(QM_ExtraItems.LoadSpec());

		m_iPendingChanges++;
		GetGame().GetCallqueue().Remove(Commit_S);
		GetGame().GetCallqueue().CallLater(Commit_S, COMMIT_DELAY_MS, false);
		QM_Log.Info("Arsenal", "QM_Browser_Changed", string.Format("player %1: %2 items switched on for everyone (%3)", playerId, switched, reason));
		return switched;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: saves arsenal.json and sends the new rules to every player (QM_ConfigReload.ScheduleApply_S)
	protected void Commit_S()
	{
		int start = System.GetTickCount();
		bool saved = Save();
		QM_ConfigReload.ScheduleApply_S();
		QM_Log.Info("Arsenal", "QM_Browser_Saved", string.Format("%1 changes: arsenal.json saved: %2 (%3 ms), rules sent to the players", m_iPendingChanges, saved, System.GetTickCount() - start));
		m_iPendingChanges = 0;
		// Saved: whatever was staged is the saved state now (also after a base kit toggle or a release)
		m_Committed = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server, review page "Confirm": the staged switches become the rules, arsenal.json is saved (.bak first) and
	//! the rules go to every player once
	protected void Confirm_S(int playerId)
	{
		string text;
		int changes = Diff(text);
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (changes == 0)
		{
			m_Committed = null;
			if (controller)
				controller.QM_Notify("QM_Review_Nothing");

			return;
		}

		QM_RuleStore.ReloadFile();
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.QM_SetExtraItems_S(QM_ExtraItems.LoadSpec());

		GetGame().GetCallqueue().Remove(Commit_S);
		Commit_S();
		// Joined with +: the review text grows with the switches (rule 11)
		QM_Log.Info("Arsenal", "QM_Browser_Confirmed", "player " + playerId + " (" + GetGame().GetPlayerManager().GetPlayerName(playerId) + ") confirmed " + changes + " arsenal switches:\n" + text);
		if (controller)
			controller.QM_Notify("QM_Review_Confirmed", changes.ToString());
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the IFAK set in arsenal.json. \return false if none is set here
	bool GetIfak(notnull set<string> outGuids)
	{
		if (!m_Ifak)
			return false;

		foreach (string guid : m_Ifak)
			outGuids.Insert(guid);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The IFAK that applies: set here, else the live rules' list (whitelist.json), else every medical item
	set<string> IfakOf()
	{
		if (m_Ifak)
			return m_Ifak;

		QM_RuleContext context = QM_RuleStore.Get().GetContext();
		if (!context.m_bIfakAll)
			return context.m_Ifak;

		set<string> all = new set<string>();
		array<ResourceName> medical = {};
		GetMedicalItems(medical);
		foreach (ResourceName prefab : medical)
			all.Insert(QM_LoadoutApplier.ToGuid(prefab));

		return all;
	}

	//------------------------------------------------------------------------------------------------
	//! Server, settings page: the IFAK becomes these GUIDs; saved like a base kit toggle (switches staged in the
	//! browser are saved with it), the rules are sent again. \return false if nothing changed
	bool SetIfak_S(notnull set<string> guids, int playerId)
	{
		set<string> current = IfakOf();
		bool same = current.Count() == guids.Count();
		foreach (string guid : guids)
		{
			if (!current.Contains(guid))
				same = false;
		}

		if (same)
			return false;

		m_Ifak = new set<string>();
		foreach (string ifakGuid : guids)
			m_Ifak.Insert(ifakGuid);

		if (m_Committed)
			m_Committed.m_Ifak = m_Ifak;

		QM_RuleStore.ReloadFile();
		m_iPendingChanges++;
		GetGame().GetCallqueue().Remove(Commit_S);
		GetGame().GetCallqueue().CallLater(Commit_S, COMMIT_DELAY_MS, false);
		QM_Log.Info("Arsenal", "QM_Ifak_Changed", string.Format("player %1: the IFAK has %2 medical items now", playerId, m_Ifak.Count()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Self-test: the pending save is dropped, arsenal.json stays as it was
	void CancelCommit()
	{
		GetGame().GetCallqueue().Remove(Commit_S);
		m_iPendingChanges = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Every catalogued medical item of the loaded mods, in the browser's order (mod, then path): the same list on
	//! the server and every client, the settings page's IFAK buttons map to it by index
	static void GetMedicalItems(notnull array<ResourceName> outPrefabs)
	{
		array<ResourceName> all = {};
		GetItems(all);
		outPrefabs.Clear();
		foreach (ResourceName prefab : all)
		{
			if (IsMedical(prefab))
				outPrefabs.Insert(prefab);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsMedical(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		return info && info.m_sCategory == QM_ItemCategory.MEDICAL;
	}

	//------------------------------------------------------------------------------------------------
	//! The staged switches against the saved state, per target: "target|on|off|default|mods" lines, mods as
	//! "mod:count,mod:count" (the first REVIEW_MODS), and "+faction|count" for items added to a faction's crate.
	//! \return how many switches differ
	int Diff(out string text)
	{
		text = string.Empty;
		if (!m_Committed)
			return 0;

		array<string> targets = {EVERYONE};
		foreach (string profileId, map<string, int> unused : m_mProfiles)
			targets.Insert(profileId);

		foreach (string committedId, map<string, int> committedRules : m_Committed.m_mProfiles)
		{
			if (!targets.Contains(committedId))
				targets.Insert(committedId);
		}

		int total;
		foreach (string target : targets)
		{
			set<string> keys = new set<string>();
			map<string, int> staged = m_mEveryone;
			map<string, int> saved = m_Committed.m_mEveryone;
			if (target != EVERYONE)
			{
				staged = m_mProfiles.Get(target);
				saved = m_Committed.m_mProfiles.Get(target);
			}

			if (staged)
			{
				foreach (string stagedKey, int stagedRule : staged)
					keys.Insert(stagedKey);
			}

			if (saved)
			{
				foreach (string savedKey, int savedRule : saved)
					keys.Insert(savedKey);
			}

			int on, off, reset;
			map<string, int> perMod = new map<string, int>();
			foreach (string prefab : keys)
			{
				int now = RuleOf(target, prefab);
				if (now == m_Committed.RuleOf(target, prefab))
					continue;

				if (now > 0)
					on++;
				else if (now < 0)
					off++;
				else
					reset++;

				string mod = ModOf(prefab);
				perMod.Set(mod, perMod.Get(mod) + 1);
			}

			if (on + off + reset == 0)
				continue;

			total += on + off + reset;
			string mods;
			int listed;
			foreach (string modId, int count : perMod)
			{
				if (listed == REVIEW_MODS)
				{
					mods += ",+" + (perMod.Count() - REVIEW_MODS);
					break;
				}

				if (listed > 0)
					mods += ",";

				mods += ModTitle(modId) + ":" + count;
				listed++;
			}

			text += target + "|" + on + "|" + off + "|" + reset + "|" + mods + "\n";
		}

		foreach (string factionKey, set<string> extra : m_mExtra)
		{
			set<string> savedExtra = m_Committed.m_mExtra.Get(factionKey);
			int added;
			foreach (string extraItem : extra)
			{
				if (!savedExtra || !savedExtra.Contains(extraItem))
					added++;
			}

			if (added > 0)
				text += "+" + factionKey + "|" + added + "\n";
		}

		return total;
	}

	//------------------------------------------------------------------------------------------------
	protected static void BuildGuidMap()
	{
		array<QM_ItemInfo> items = {};
		int count = QM_ItemDatabase.Get().GetItems(items);
		if (s_mByGuid && s_mByGuid.Count() == count)
			return;

		s_mByGuid = new map<string, ResourceName>();
		foreach (QM_ItemInfo info : items)
			s_mByGuid.Set(QM_LoadoutApplier.ToGuid(info.m_sPrefab), info.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Counts per mod for one faction and target (browser view Faction > Mod > Category, Ben 18 December 2026):
	//! "factionKey", then "mod|on|total|switchedOn" per mod with items
	protected string Summary(string target, string factionKey)
	{
		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		map<string, int> on = new map<string, int>();
		map<string, int> total = new map<string, int>();
		map<string, int> switchedOn = new map<string, int>();
		foreach (ResourceName prefab : prefabs)
		{
			string mod = ModOf(prefab);
			total.Set(mod, total.Get(mod) + 1);
			string state = StateOf(prefab, factionKey, target);
			if (CountsOn(state))
				on.Set(mod, on.Get(mod) + 1);

			if (CountsSwitchedOn(state))
				switchedOn.Set(mod, switchedOn.Get(mod) + 1);
		}

		// Joined with +: one line per mod (rule 11); the first line also says how many switches are staged
		string staged;
		string text = factionKey + "|" + Diff(staged);
		foreach (string modId, int count : total)
			text += "\n" + modId + "|" + on.Get(modId) + "|" + count + "|" + switchedOn.Get(modId);

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Counts per faction of the mission for one mod and target (view Mod > Faction, Ben 19 December 2026):
	//! "modId|staged", then "faction|on|total|switchedOn" per faction
	protected string SummaryOfMod(string target, string modId)
	{
		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		array<ResourceName> ofMod = {};
		foreach (ResourceName prefab : prefabs)
		{
			if (ModOf(prefab) == modId)
				ofMod.Insert(prefab);
		}

		string staged;
		string text = modId + "|" + Diff(staged);
		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			string key = faction.GetFactionKey();
			int on, switchedOn;
			foreach (ResourceName item : ofMod)
			{
				string state = StateOf(item, key, target);
				if (CountsOn(state))
					on++;

				if (CountsSwitchedOn(state))
					switchedOn++;
			}

			// Joined with + (rule 11)
			text += "\n" + key + "|" + on + "|" + ofMod.Count() + "|" + switchedOn;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! The rule that keeps an item off although the browser switched it on, as "#string key|param|param" for the
	//! admin's language. The rule engine's reason (QM_RuleEngine.Evaluate, English log text) is sorted by its
	//! beginning; anything unknown is sent as it is.
	protected string WhyOff(string factionKey, string target, string guid)
	{
		BuildGuidMap();
		ResourceName prefab = s_mByGuid.Get(guid);
		if (prefab.IsEmpty())
			return string.Empty;

		if (!IsInCrate(prefab, factionKey))
			return "#QM_Why_NotInCrate";

		// Everyone: the rules of a player without a profile (StateOf asks the same)
		QM_RuleProfile profile;
		if (target != EVERYONE)
			profile = QM_RuleStore.Get().FindProfile(target);

		string reason;
		if (QM_RuleEngine.Evaluate(profile, QM_RuleStore.Get().GetContext(), prefab, reason, factionKey))
			return string.Empty;

		if (reason.StartsWith("medical kits"))
			return "#QM_Why_MedicalKits";

		if (reason.StartsWith("in no arsenal catalog"))
			return "#QM_Why_Unclassified";

		if (reason.StartsWith("item of hostile faction"))
			return "#QM_Why_Hostile";

		if (reason.Contains("is not allowed by profile"))
		{
			string category = reason.Substring(0, reason.IndexOf(" is not allowed"));
			return string.Format("#QM_Why_Category|%1|%2", target, category);
		}

		if (reason.StartsWith("denied by profile") || reason.StartsWith("switched off for everyone"))
		{
			// The rule that decided (QM_RuleEngine.ResolveLineage); one on a parent prefab is named by its file, the admin
			// looks for it in whitelist.json or arsenal.json
			string decidedBy;
			QM_RuleEngine.ResolveLineage(profile, QM_RuleStore.Get().GetContext(), QM_ItemDatabase.Get().LineageOf(prefab), decidedBy);
			if (!decidedBy.IsEmpty() && decidedBy != guid)
			{
				ResourceName parent = "{" + decidedBy + "}";
				return string.Format("#QM_Why_DenyParent|%1|%2", target, FilePath.StripPath(parent.GetPath()));
			}

			return string.Format("#QM_Why_Deny|%1", target);
		}

		return reason;
	}

	//------------------------------------------------------------------------------------------------
	//! "mod|faction" + "\n" + "GUID" + state character per item of the mod, without separators (16 + 1 characters each)
	protected string States(string factionKey, string target, string modId)
	{
		array<ResourceName> prefabs = {};
		GetItems(prefabs);
		string text;
		foreach (ResourceName prefab : prefabs)
		{
			if (ModOf(prefab) == modId)
				text += QM_LoadoutApplier.ToGuid(prefab) + StateOf(prefab, factionKey, target);
		}

		return modId + "|" + factionKey + "\n" + text;
	}
}
