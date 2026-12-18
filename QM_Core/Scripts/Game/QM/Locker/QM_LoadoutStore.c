//! One loadout from loadouts.json (design: Data files and schemas).
class QM_Loadout
{
	string m_sId;
	string m_sName;
	//! "faction" in loadouts.json: one key, a comma list ("US, BWAR") or "*"; read it with IsForFaction, never with ==
	//! (review 18 December 2026: Move compared the whole text). Roles keep one key in QM_Role.m_sFaction.
	string m_sFactions;
	string m_sCharacterPrefab;

	//! Seconds; -1 = use locker.defaultCooldownSec from quartermaster.json
	int m_iCooldownSec = -1;

	//! Only used in the Fixed cost mode (M6)
	int m_iCost;

	//! The gear: "gear" in loadouts.json (stage 2, QM_LoadoutModel); converted from "data" when a file has none
	ref QM_LoadoutModel m_Gear;

	//! "data": the vanilla loadout string (SCR_PlayerArsenalLoadout format) of loadouts written before stage 2 and of
	//! every capture. Kept for one release, so a server that goes back to 1.9.6 still reads its loadouts; QM itself
	//! uses m_Gear.
	string m_sData;

	//------------------------------------------------------------------------------------------------
	//! "faction" may name one faction ("BWAR"), several ("BWAR, US") or every faction ("*") (Ben, 11 December 2026:
	//! the unit plays as BWAR on one scenario and as US renamed "Bundeswehr" on another)
	bool IsForFaction(string factionKey)
	{
		if (m_sFactions == factionKey || m_sFactions == QM_RoleStore.ANY_FACTION)
			return true;

		if (factionKey.IsEmpty() || !m_sFactions.Contains(","))
			return false;

		return QM_Str.ListContains(m_sFactions, factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! The faction the taker's soldier must have: the taker's own if the loadout is for it, else the loadout's
	string FactionFor(string takerFactionKey)
	{
		if (IsForFaction(takerFactionKey))
			return takerFactionKey;

		return m_sFactions;
	}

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

	//------------------------------------------------------------------------------------------------
	//! Repair of one loadout (QM_LoadoutStore.Repair): takes out items no loaded mod provides, drops "itemNames"
	//! entries of items it no longer holds and "data" if the gear is readable. apply false: only counts.
	//! \param[out] list up to four item names and "+N" \param[out] full all of them \return true if it changes
	bool Repair(bool apply, out int removed, out int staleNames, out string list, out string full)
	{
		QM_LoadoutModel gear = GetGear();
		if (!gear)
			return false;

		array<string> missing = {};
		array<ResourceName> removedPrefabs = {};
		removed = gear.m_Root.RemoveMissing(missing, removedPrefabs, apply);

		// GUIDs the loadout holds afterwards. Applied: what is still in the gear. Preview: all of them minus what would
		// be taken out (a GUID may be in both)
		array<string> guids = {};
		GetGuids(guids);
		map<string, int> left = new map<string, int>();
		foreach (string guid : guids)
			left.Set(guid, left.Get(guid) + 1);

		if (!apply)
		{
			foreach (ResourceName removedPrefab : removedPrefabs)
			{
				string removedGuid = QM_LoadoutApplier.ToGuid(removedPrefab);
				left.Set(removedGuid, left.Get(removedGuid) - 1);
			}
		}

		// Named before the names are tidied up; joined with +, the list grows with the loadout (rule 11)
		foreach (int i, string prefab : missing)
		{
			string name = NameOf(QM_LoadoutApplier.ToGuid(prefab));
			if (name.IsEmpty())
				name = prefab;

			full += " " + name;
			if (i < 4)
			{
				if (i > 0)
					list += ", ";

				list += name;
			}
		}

		if (missing.Count() > 4)
			list += " +" + (missing.Count() - 4);

		for (int n = m_aItemNames.Count() - 1; n >= 0; n--)
		{
			string entry = m_aItemNames[n];
			int equals = entry.IndexOf("=");
			if (equals > 0 && left.Get(entry.Substring(0, equals)) > 0)
				continue;

			staleNames++;
			if (apply)
				m_aItemNames.Remove(n);
		}

		bool oldData = !m_sData.IsEmpty();
		if (apply)
			m_sData = string.Empty;

		return removed > 0 || staleNames > 0 || oldData;
	}

	//------------------------------------------------------------------------------------------------
	//! GUIDs of the loadout's items, the character first
	void GetGuids(notnull array<string> outGuids)
	{
		QM_LoadoutModel gear = GetGear();
		if (!gear)
			return;

		array<ResourceName> prefabs = {};
		gear.GetPrefabs(prefabs);
		foreach (ResourceName prefab : prefabs)
			outGuids.Insert(QM_LoadoutApplier.ToGuid(prefab));
	}

	//! Prefab per quick slot (index = slot - 1, empty: no item), reported by the capturing player (QM_QuickSlots)
	ref array<string> m_aQuickSlots = {};

	//! Role IDs this loadout is meant for (roles.json); empty: open to every role of the faction
	ref array<string> m_aRoles = {};

	//! "active" in loadouts.json (loadout management, 1.9.1): an inactive loadout is never offered
	bool m_bActive = true;

	//! "itemNames" (1.9.6): "GUID=file name" per item, written where the items' mods are loaded, so a server
	//! without one of them can still name the missing item (Ben, 10 December 2026: a GUID helps nobody)
	ref array<string> m_aItemNames = {};

	//------------------------------------------------------------------------------------------------
	//! \return the stored file name of the item, empty if unknown
	string NameOf(string guid)
	{
		string prefix = guid + "=";
		foreach (string entry : m_aItemNames)
		{
			if (entry.StartsWith(prefix))
				return QM_Str.Tail(entry, prefix.Length());
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds the names of the loadout's items this machine knows. \return true if a name was added
	bool FillItemNames()
	{
		array<string> guids = {};
		GetGuids(guids);
		bool added;
		foreach (string guid : guids)
		{
			if (guid.IsEmpty() || !NameOf(guid).IsEmpty())
				continue;

			ResourceName prefab = "{" + guid + "}";
			string path = prefab.GetPath();
			if (path.IsEmpty())
				continue;

			m_aItemNames.Insert(guid + "=" + FilePath.StripExtension(FilePath.StripPath(path)));
			added = true;
		}

		return added;
	}

	//------------------------------------------------------------------------------------------------
	//! Items of the loadout this machine does not know, so a mod that brings them is not loaded: applying the
	//! loadout fails on them. Named from "itemNames", else by GUID. \return how many were found
	int FindMissingItems(notnull array<string> outNames)
	{
		array<string> guids = {};
		GetGuids(guids);
		set<string> seen = new set<string>();
		foreach (string guid : guids)
		{
			if (guid.IsEmpty() || seen.Contains(guid))
				continue;

			seen.Insert(guid);
			ResourceName prefab = "{" + guid + "}";
			if (!prefab.GetPath().IsEmpty())
				continue;

			string name = NameOf(guid);
			if (name.IsEmpty())
				name = guid;

			outNames.Insert(name);
		}

		return outNames.Count();
	}

	//------------------------------------------------------------------------------------------------
	bool IsOpen()
	{
		return m_aRoles.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	bool IsForRole(string roleId)
	{
		return !roleId.IsEmpty() && m_aRoles.Contains(roleId);
	}
}

//! Server-side store of $profile:Quartermaster/loadouts.json. Loaded at game start, written after a capture.
//! The file stays the admin's: QM keeps unknown order and only appends.
class QM_LoadoutStore
{
	protected static ref QM_LoadoutStore s_Instance;

	protected static const int VERSION = 1;
	protected static const int MAX_ID_LENGTH = 32;

	protected ref array<ref QM_Loadout> m_aLoadouts = {};

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
	static QM_LoadoutStore Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_LoadoutStore();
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
		QM_LoadoutStore loaded = new QM_LoadoutStore();
		if (!loaded.Load())
			return false;

		s_Instance = loaded;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aLoadouts.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Loadouts of one faction in file order, at most maxCount; inactive ones only with withInactive
	int GetForFaction(string factionKey, int maxCount, notnull array<QM_Loadout> outLoadouts, bool withInactive = false)
	{
		outLoadouts.Clear();
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			if (outLoadouts.Count() >= maxCount)
				break;

			if (loadout.IsForFaction(factionKey) && (withInactive || loadout.m_bActive))
				outLoadouts.Insert(loadout);
		}

		return outLoadouts.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Adds a loadout with a unique ID derived from its name and writes the file.
	//! \return the stored loadout or null if the file could not be written
	QM_Loadout Add(string name, string factionKey, string characterPrefab, string data, array<string> roles = null)
	{
		QM_Loadout loadout = new QM_Loadout();
		loadout.m_sId = MakeUniqueId(name, factionKey);
		loadout.m_sName = name;
		loadout.m_sFactions = factionKey;
		loadout.m_sCharacterPrefab = characterPrefab;
		loadout.m_sData = data;
		loadout.GetGear();
		loadout.FillItemNames();
		if (roles)
			loadout.m_aRoles.Copy(roles);

		m_aLoadouts.Insert(loadout);

		if (!Save())
		{
			m_aLoadouts.RemoveItem(loadout);
			return null;
		}

		return loadout;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the loadout with this ID, or null
	QM_Loadout Find(string id)
	{
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			if (loadout.m_sId == id)
				return loadout;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the gear of a loadout; ID, name, faction, roles and cooldown stay. Writes the file.
	//! \return false if there is no such loadout or the file could not be written (the old gear is kept)
	bool Replace(string id, string characterPrefab, string data)
	{
		QM_Loadout loadout = Find(id);
		if (!loadout)
			return false;

		string oldPrefab = loadout.m_sCharacterPrefab;
		string oldData = loadout.m_sData;
		QM_LoadoutModel oldGear = loadout.m_Gear;
		loadout.m_sCharacterPrefab = characterPrefab;
		loadout.m_sData = data;
		loadout.m_Gear = null;
		loadout.GetGear();
		loadout.FillItemNames();
		if (Save())
			return true;

		loadout.m_sCharacterPrefab = oldPrefab;
		loadout.m_sData = oldData;
		loadout.m_Gear = oldGear;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Removes a loadout and writes the file. \return false if there is no such loadout or the file could not be written
	bool Remove(string id)
	{
		QM_Loadout loadout = Find(id);
		if (!loadout)
			return false;

		int index = m_aLoadouts.Find(loadout);
		m_aLoadouts.RemoveOrdered(index);
		if (Save())
			return true;

		m_aLoadouts.InsertAt(loadout, index);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management: moves the loadout before the previous (step -1) or after the next (step 1) loadout the
	//! admin sees, every loadout for factionKey (a loadout for "US, BWAR" sits in the US list too; comparing the whole
	//! faction text skipped it, review 18 December 2026); the file order is the offer order.
	//! \return false at the end of the list or if the file could not be written
	bool Move(string id, int step, string factionKey)
	{
		QM_Loadout loadout = Find(id);
		if (!loadout || step == 0)
			return false;

		int index = m_aLoadouts.Find(loadout);
		int other = index + step;
		while (other >= 0 && other < m_aLoadouts.Count() && !m_aLoadouts[other].IsForFaction(factionKey))
		{
			other += step;
		}

		if (other < 0 || other >= m_aLoadouts.Count())
			return false;

		m_aLoadouts.SwapItems(index, other);
		if (Save())
			return true;

		m_aLoadouts.SwapItems(index, other);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management: switches a loadout on or off. \return false if there is no such loadout or the file could not be written
	bool SetActive(string id, bool active)
	{
		QM_Loadout loadout = Find(id);
		if (!loadout)
			return false;

		bool old = loadout.m_bActive;
		loadout.m_bActive = active;
		if (Save())
			return true;

		loadout.m_bActive = old;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management, edit dialog: name, factions ("US, BWAR" or "*") and roles in one write; the ID stays
	bool Edit(string id, string name, string factions, notnull array<string> roles)
	{
		QM_Loadout loadout = Find(id);
		if (!loadout || name.IsEmpty() || factions.IsEmpty())
			return false;

		string oldName = loadout.m_sName;
		string oldFactions = loadout.m_sFactions;
		array<string> oldRoles = {};
		oldRoles.Copy(loadout.m_aRoles);
		loadout.m_sName = name;
		loadout.m_sFactions = factions;
		loadout.m_aRoles.Copy(roles);
		if (Save())
			return true;

		loadout.m_sName = oldName;
		loadout.m_sFactions = oldFactions;
		loadout.m_aRoles.Copy(oldRoles);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Role manager: a role was deleted (Ben, 10 December 2026). Loadouts only for that role become inactive and keep
	//! their roles, so the locker menu can switch them on again; loadouts for several roles lose the ID. Writes the
	//! file if anything changed. \return how many loadouts were switched off, -1 if the file could not be written
	int ForgetRole(string roleId)
	{
		int switchedOff;
		bool changed;
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			if (!loadout.IsForRole(roleId))
				continue;

			changed = true;
			if (loadout.m_aRoles.Count() == 1)
			{
				if (loadout.m_bActive)
					switchedOff++;

				loadout.m_bActive = false;
			}
			else
			{
				loadout.m_aRoles.RemoveItem(roleId);
			}
		}

		if (changed && !Save())
			return -1;

		return switchedOff;
	}

	//------------------------------------------------------------------------------------------------
	//! Reads loadouts.json again (after an admin edited it, or in the self-test)
	void Reload()
	{
		Load();
	}

	//------------------------------------------------------------------------------------------------
	protected bool Load()
	{
		m_aLoadouts.Clear();

		if (!FileIO.FileExists(QM_Paths.LOADOUTS))
		{
			if (Save())
				QM_Log.Info("Locker", "QM_Loadouts_Created", QM_Paths.LOADOUTS);

			return true;
		}

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.LOADOUTS))
		{
			QM_Log.Error("Locker", "QM_Config_Invalid", "loadouts.json is not valid JSON, no loadouts are offered");
			return false;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Locker", "QM_Config_Invalid", string.Format("loadouts.json version %1 is newer than this QM version (%2), no loadouts are offered", version, VERSION));
			return false;
		}

		int count;
		if (!context.StartArray("loadouts", count))
		{
			QM_Log.Warn("Locker", "QM_Config_Invalid", "loadouts.json has no 'loadouts' list");
			return false;
		}

		set<string> ids = new set<string>();
		int hadNoGear;
		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_Loadout loadout = new QM_Loadout();
			context.ReadValue("id", loadout.m_sId);
			context.ReadValue("name", loadout.m_sName);
			context.ReadValue("faction", loadout.m_sFactions);
			context.ReadValue("characterPrefab", loadout.m_sCharacterPrefab);
			context.ReadValue("data", loadout.m_sData);
			// "gear" (stage 2): an object, so DoesObjectExist before StartObject (JsonLoadContext skips missing
			// objects and would read on in the wrong place)
			if (context.DoesObjectExist("gear") && context.StartObject("gear"))
			{
				loadout.m_Gear = QM_LoadoutModel.Read(context);
				context.EndObject();
				if (!loadout.m_Gear)
					QM_Log.Warn("Locker", "QM_Config_Invalid", string.Format("loadouts.json entry %1: 'gear' is not readable, 'data' is used if present", i + 1));
			}
			else
			{
				hadNoGear++;
			}

			array<string> itemNames = {};
			if (context.ReadValue("itemNames", itemNames) && itemNames)
				loadout.m_aItemNames.Copy(itemNames);
			ReadQuickSlots(context, loadout.m_aQuickSlots);
			ReadRoles(context, loadout.m_aRoles);

			int number;
			if (context.ReadValue("cooldownSec", number))
				loadout.m_iCooldownSec = number;

			if (context.ReadValue("cost", number))
				loadout.m_iCost = number;

			bool active;
			if (context.ReadValue("active", active))
				loadout.m_bActive = active;

			context.EndObject();

			string problem = Validate(loadout, ids);
			if (!problem.IsEmpty())
			{
				QM_Log.Warn("Locker", "QM_Config_Invalid", string.Format("loadouts.json entry %1 skipped: %2", i + 1, problem));
				continue;
			}

			ids.Insert(loadout.m_sId);
			m_aLoadouts.Insert(loadout);
		}

		context.EndArray();
		// Names of the items for loadouts written before 1.9.6 (or on a server that lacked a mod)
		int named;
		foreach (QM_Loadout toName : m_aLoadouts)
		{
			if (toName.FillItemNames())
				named++;
		}

		// Loadouts read from "data" only get their "gear" written (stage 2); "data" stays
		if (hadNoGear > 0)
			QM_Log.Info("Locker", "QM_Loadouts_Converted", string.Format("%1 loadouts had no 'gear' and got it from 'data' (loadout format 2); 'data' stays for older QM versions", hadNoGear));

		if (named > 0 || hadNoGear > 0)
			Save();

		// Tell the admin at the start which loadouts will fail, before a player finds out at the locker
		int broken = CheckLoadouts();

		QM_Log.Info("Locker", "QM_Loadouts_Loaded", string.Format("%1 loadouts (item names added to %2, %3 with items this server does not load)", m_aLoadouts.Count(), named, broken));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return empty if valid, otherwise the reason
	protected string Validate(QM_Loadout loadout, set<string> knownIds)
	{
		if (!IsValidId(loadout.m_sId))
			return string.Format("id '%1' must use a-z, 0-9, _ and -, up to %2 characters", loadout.m_sId, MAX_ID_LENGTH);

		if (knownIds.Contains(loadout.m_sId))
			return string.Format("id '%1' is used twice", loadout.m_sId);

		if (loadout.m_sName.IsEmpty())
			return string.Format("'%1' has no name", loadout.m_sId);

		if (loadout.m_sFactions.IsEmpty())
			return string.Format("'%1' has no faction", loadout.m_sId);

		if (!loadout.GetGear())
			return string.Format("'%1' has no readable gear (neither 'gear' nor 'data')", loadout.m_sId);

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Server, "Repair loadouts" (design: Repair loadout, the safe choice of "Repair all"): takes every item no loaded
	//! mod provides out of every loadout, with its content, and tidies up: "itemNames" entries of items the loadout no
	//! longer holds, and "data" (the vanilla text before stage 2) where the loadout has readable "gear" (Ben,
	//! 18 December 2026: QM before 1.9.9 cannot read such a loadout any more, loadouts.json.bak keeps it).
	//! The Game Master sees a preview first (apply false: nothing changes, QM_RepairDialog), and the server works the
	//! repair out again on confirm instead of trusting the preview.
	//! \param[out] items items taken out \param[out] names, data name entries and "data" fields dropped
	//! \param outLines one line per loadout with items taken out: "name (faction): item, item, ... +N"
	//! \return how many loadouts change
	int Repair(bool apply, out int items, out int names, out int data, notnull array<string> outLines)
	{
		int changed;
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			int removed, staleNames;
			string list, full;
			bool oldData = !loadout.m_sData.IsEmpty();
			if (!loadout.Repair(apply, removed, staleNames, list, full))
				continue;

			changed++;
			items += removed;
			names += staleNames;
			if (oldData)
				data++;

			if (removed == 0)
				continue;

			outLines.Insert(loadout.m_sName + " (" + loadout.m_sFactions + "): " + list);
			if (apply)
				QM_Log.Info("Locker", "QM_Loadout_Repaired", "loadout " + loadout.m_sId + " (" + loadout.m_sName + "): took out " + removed + " item(s) no loaded mod provides:" + full);
		}

		if (changed == 0 || !apply)
			return changed;

		string backup = QM_Paths.LOADOUTS + ".bak";
		if (FileIO.FileExists(QM_Paths.LOADOUTS))
		{
			FileIO.DeleteFile(backup);
			FileIO.CopyFile(QM_Paths.LOADOUTS, backup);
		}

		Save();
		return changed;
	}

	//------------------------------------------------------------------------------------------------
	//! Logs every loadout with items no loaded mod provides. \return how many loadouts are affected
	protected int CheckLoadouts()
	{
		int broken;
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			array<string> missing = {};
			if (loadout.FindMissingItems(missing) == 0)
				continue;

			broken++;
			// Joined with +, not Format: the list grows with the loadout (CLAUDE.md rule 11)
			string list;
			foreach (string name : missing)
			{
				list += " " + name;
			}

			// Lenient apply (default) still equips the rest; locker.strictApply refuses the whole loadout
			string outcome = "is applied without them";
			if (QM_Config.Get().m_bLockerStrictApply)
				outcome = "cannot be applied (locker.strictApply)";

			QM_Log.Warn("Locker", "QM_Loadout_ItemsMissing", "loadout " + loadout.m_sId + " (" + loadout.m_sName + ", " + loadout.m_sFactions + ") " + outcome + ", " + missing.Count() + " item(s) not loaded on this server:" + list);
		}

		return broken;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Save()
	{
		if (!QM_Paths.EnsureDirectory())
		{
			QM_Log.Error("Locker", "QM_Config_Invalid", "cannot create " + QM_Paths.DIRECTORY);
			return false;
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);
		context.WriteValue("gameVersion", GetGame().GetBuildVersion());

		int count = m_aLoadouts.Count();
		context.StartArray("loadouts", count);
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			context.StartObject();
			context.WriteValue("id", loadout.m_sId);
			context.WriteValue("name", loadout.m_sName);
			context.WriteValue("faction", loadout.m_sFactions);
			context.WriteValue("characterPrefab", loadout.m_sCharacterPrefab);
			context.WriteValue("cooldownSec", loadout.m_iCooldownSec);
			context.WriteValue("cost", loadout.m_iCost);
			if (!loadout.m_bActive)
				context.WriteValue("active", false);
			if (!loadout.IsOpen())
				context.WriteValue("roles", loadout.m_aRoles);

			QM_LoadoutModel gear = loadout.GetGear();
			if (gear)
			{
				context.StartObject("gear");
				gear.Write(context);
				context.EndObject();
			}

			// The vanilla text only while it could not be read into "gear" (review 18 December 2026: every capture
			// stored both, the file was twice as long); an old file loses it on the first write after the conversion
			if (!gear && !loadout.m_sData.IsEmpty())
				context.WriteValue("data", loadout.m_sData);

			if (QM_QuickSlots.HasEntries(loadout.m_aQuickSlots))
				context.WriteValue("quickSlots", loadout.m_aQuickSlots);

			if (!loadout.m_aItemNames.IsEmpty())
				context.WriteValue("itemNames", loadout.m_aItemNames);

			context.EndObject();
		}

		context.EndArray();

		if (!context.SaveToFile(QM_Paths.LOADOUTS))
		{
			QM_Log.Error("Locker", "QM_Config_Invalid", "cannot write " + QM_Paths.LOADOUTS);
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected string MakeUniqueId(string name, string factionKey)
	{
		// Names from the game are string table keys such as "#AR-Role_Grenadier"; the ID uses the last part
		string readable = name;
		if (name.IndexOf("#") == 0)
		{
			int lastUnderscore = name.LastIndexOf("_");
			if (lastUnderscore >= 0 && lastUnderscore < name.Length() - 1)
				readable = name.Substring(lastUnderscore + 1, name.Length() - lastUnderscore - 1);
		}

		string baseId = Slug(factionKey + "_" + readable);
		if (baseId.IsEmpty())
			baseId = "loadout";

		string id = baseId;
		int suffix = 2;
		while (HasId(id))
		{
			string tail = "_" + suffix.ToString();
			id = baseId.Substring(0, Math.Min(baseId.Length(), MAX_ID_LENGTH - tail.Length())) + tail;
			suffix++;
		}

		return id;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: stores the quick bar the capturing player reported for a loadout
	bool SetQuickSlots(string id, notnull array<string> slots)
	{
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			if (loadout.m_sId != id)
				continue;

			loadout.m_aQuickSlots.Copy(slots);
			return Save();
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! "quickSlots": list of prefab names, one per quick slot; a missing key leaves the list empty
	static void ReadQuickSlots(notnull JsonLoadContext context, notnull array<string> target)
	{
		array<string> slots = {};
		if (context.ReadValue("quickSlots", slots) && slots)
			target.Copy(slots);
	}

	//------------------------------------------------------------------------------------------------
	//! "roles": list of role IDs; a missing key or an empty list makes the loadout open to every role
	protected static void ReadRoles(notnull JsonLoadContext context, notnull array<string> target)
	{
		array<string> roles = {};
		if (!context.ReadValue("roles", roles) || !roles)
			return;

		foreach (string entry : roles)
		{
			string roleId = entry.Trim();
			if (!roleId.IsEmpty() && !target.Contains(roleId))
				target.Insert(roleId);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, after the roles are published: warns about role IDs that the role source does not know.
	//! The loadout stays: an unknown role only means nobody holds it, so only GM and "all" see the loadout.
	void CheckRoles()
	{
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			foreach (string roleId : loadout.m_aRoles)
			{
				if (!QM_RoleService.FindRole(roleId))
					QM_Log.Warn("Locker", "QM_Config_Invalid", string.Format("loadouts.json '%1': role '%2' is not in the role catalog", loadout.m_sId, roleId));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasId(string id)
	{
		foreach (QM_Loadout loadout : m_aLoadouts)
		{
			if (loadout.m_sId == id)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Lowercase, a-z 0-9 _ -, other characters become _, at most MAX_ID_LENGTH
	protected static string Slug(string text)
	{
		text.ToLower();
		string result;
		for (int i = 0; i < text.Length() && result.Length() < MAX_ID_LENGTH; i++)
		{
			string c = text.Get(i);
			if (IsIdCharacter(c))
				result += c;
			else if (!result.IsEmpty() && result.Get(result.Length() - 1) != "_")
				result += "_";
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsValidId(string id)
	{
		if (id.IsEmpty() || id.Length() > MAX_ID_LENGTH)
			return false;

		for (int i = 0; i < id.Length(); i++)
		{
			if (!IsIdCharacter(id.Get(i)))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsIdCharacter(string c)
	{
		return "abcdefghijklmnopqrstuvwxyz0123456789_-".Contains(c);
	}
}
