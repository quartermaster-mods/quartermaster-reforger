//! Extra arsenal items per faction (whitelist.json "extraItems"). The admin adds items of other factions or mods to a
//! faction's arsenal, for example RHS optics to the Bundeswehr:
//!
//!   "extraItems": { "BWAR": ["RHS_USAF:optic", "RHS_AFRF:launcher", "{GUID}Prefabs/.../Item.et"], "US": ["RHS_USAF"] }
//!
//! Entry forms: a faction key (its whole arsenal), "faction:category" (QM_ItemCategory), or one prefab.
//! Weapons bring their ammo: magazines whose well fits a muzzle of an added weapon (QM_ItemInfo.m_aWells; a rocket
//! fits its launcher the same way, Launcher_RPG7_base.et:116 and Ammo_Rocket_PG7VM.et:35). The suffix ":noammo"
//! ("RHS_AFRF:launcher:noammo") adds the weapons alone.
//! The server reads the spec and replicates it through the game mode; every machine then adds the matching
//! catalog entries to the target faction's item catalog (SCR_EntityCatalog.QM_AddSharedEntry), so crates show the
//! items on the client and the server lets players take them. Which of them a role may take is decided by the
//! whitelist profiles, not here. Source factions that are not in the mission are read from the editor faction
//! manager of the loaded mods (QM_FactionCatalogs). Prefabs that no arsenal catalog lists cannot be added yet.
//! Items QM added for a line that is gone are taken out again on every machine (QM_RemoveSharedEntry).
class QM_ExtraItems
{
	//! The spec lines already added on this machine, one per entry: "targetFaction|entry"
	protected static ref set<string> s_Applied;
	//! "targetFaction|prefab" -> how many applied spec lines added this entry; only QM's own additions are counted
	protected static ref map<string, int> s_mAddedBy;
	//! spec line -> the prefabs it added to the target catalog
	protected static ref map<string, ref array<ResourceName>> s_mLineAdded;
	//! Prefabs no catalog listed before QM added them
	protected static ref set<ResourceName> s_WasUncatalogued;

	//! Entry suffix: add the weapons without their matching ammo
	static const string NO_AMMO = ":noammo";

	//------------------------------------------------------------------------------------------------
	//! Server: "extraItems" of whitelist.json and of the arsenal browser (arsenal.json). \return the spec, empty if
	//! there is none
	static string LoadSpec()
	{
		return LoadWhitelistSpec() + QM_ArsenalBrowser.Get().GetExtraSpec();
	}

	//------------------------------------------------------------------------------------------------
	protected static string LoadWhitelistSpec()
	{
		if (!FileIO.FileExists(QM_Paths.WHITELIST))
			return string.Empty;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.WHITELIST))
		{
			QM_Log.Error("Arsenal", "QM_Whitelist_Invalid", "whitelist.json is not valid JSON, no extra items are added");
			return string.Empty;
		}

		if (!context.DoesObjectExist("extraItems") || !context.StartObject("extraItems"))
			return string.Empty;

		// JSON objects cannot be listed by key, so ask for every faction of the mission
		string spec;
		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			string key = faction.GetFactionKey();
			array<string> entries = {};
			if (!context.ReadValue(key, entries) || !entries)
				continue;

			foreach (string entry : entries)
			{
				entry.TrimInPlace();
				if (!entry.IsEmpty())
					spec += key + "|" + entry + "\n";
			}
		}

		context.EndObject();
		return spec;
	}

	//------------------------------------------------------------------------------------------------
	//! Every machine: adds the items of the spec lines not added yet and takes out what QM added for lines that are
	//! gone (arsenal browser, reload of whitelist.json). Entries the catalog listed before QM are never removed.
	//! Retries until the faction catalogs are ready.
	static void Apply(string spec)
	{
		if (!s_Applied)
		{
			s_Applied = new set<string>();
			s_mAddedBy = new map<string, int>();
			s_mLineAdded = new map<string, ref array<ResourceName>>();
			s_WasUncatalogued = new set<ResourceName>();
		}

		array<string> lines = {};
		spec.Split("\n", lines, true);

		set<string> wanted = new set<string>();
		foreach (string specLine : lines)
			wanted.Insert(specLine);

		// Reported once: the line is forgotten, so adding it again later only finds its items already listed
		array<string> removed = {};
		foreach (string appliedLine : s_Applied)
		{
			if (!wanted.Contains(appliedLine))
				removed.Insert(appliedLine);
		}

		foreach (string removedLine : removed)
		{
			s_Applied.RemoveItem(removedLine);
			int taken = RemoveLine(removedLine);
			QM_Log.Info("Arsenal", "QM_ExtraItems_Added", string.Format("'%1' is no longer configured: %2 items taken out of the crates", removedLine, taken));
		}

		array<string> pending = {};
		foreach (string wantedLine : wanted)
		{
			if (!s_Applied.Contains(wantedLine))
				pending.Insert(wantedLine);
		}

		if (pending.IsEmpty())
			return;

		if (!AreCatalogsReady())
		{
			GetGame().GetCallqueue().CallLater(Apply, 500, false, spec);
			return;
		}

		foreach (string pendingLine : pending)
			s_Applied.Insert(pendingLine);

		// The database records the original catalogs first, so "faction:category" and the enemy rule see the
		// factions as configured by their mods
		QM_ItemDatabase database = QM_ItemDatabase.Get();
		FactionManager factionManager = GetGame().GetFactionManager();

		map<string, int> addedPerFaction = new map<string, int>();
		foreach (string line : pending)
		{
			int separator = line.IndexOf("|");
			if (separator < 1)
				continue;

			string targetKey = line.Substring(0, separator);
			string entry = line.Substring(separator + 1, line.Length() - separator - 1);

			SCR_Faction target = SCR_Faction.Cast(factionManager.GetFactionByKey(targetKey));
			SCR_EntityCatalog targetCatalog;
			if (target)
				targetCatalog = target.GetFactionEntityCatalogOfType(EEntityCatalogType.ITEM, false);

			if (!targetCatalog)
			{
				QM_Log.Warn("Arsenal", "QM_ExtraItems_Invalid", string.Format("faction '%1' has no item catalog, '%2' is skipped", targetKey, entry));
				continue;
			}

			array<SCR_EntityCatalogEntry> found = {};
			if (!Resolve(entry, factionManager, database, found))
				continue;

			int added;
			array<ResourceName> lineAdded = {};
			s_mLineAdded.Set(line, lineAdded);
			foreach (SCR_EntityCatalogEntry catalogEntry : found)
			{
				string key = targetKey + "|" + catalogEntry.GetPrefab();
				if (s_mAddedBy.Contains(key))
				{
					// Added by another line already: count this one too, so it stays while either line does
					if (!lineAdded.Contains(catalogEntry.GetPrefab()))
					{
						s_mAddedBy.Set(key, s_mAddedBy.Get(key) + 1);
						lineAdded.Insert(catalogEntry.GetPrefab());
					}

					continue;
				}

				if (!targetCatalog.QM_AddSharedEntry(catalogEntry))
					continue;

				added++;
				s_mAddedBy.Set(key, 1);
				lineAdded.Insert(catalogEntry.GetPrefab());
				// Now in an arsenal catalog, also a prefab no mod catalogs (GRS lists the MPU5 only in pouches)
				QM_ItemInfo info = database.FindOrClassify(catalogEntry.GetPrefab());
				if (!info)
					continue;

				if (!info.m_bCatalogued)
					s_WasUncatalogued.Insert(info.m_sPrefab);

				info.m_bCatalogued = true;
				if (!info.m_aFactions.Contains(targetKey))
					info.m_aFactions.Insert(targetKey);
			}

			addedPerFaction.Set(targetKey, addedPerFaction.Get(targetKey) + added);
			if (added == 0)
				QM_Log.Info("Arsenal", "QM_ExtraItems_Added", string.Format("%1: '%2' adds nothing new (%3 matching items already listed)", targetKey, entry, found.Count()));
		}

		string summary;
		foreach (string key, int count : addedPerFaction)
			summary += string.Format(" %1=+%2", key, count);

		QM_Log.Info("Arsenal", "QM_ExtraItems_Added", "extra arsenal items:" + summary);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes out of the target catalog what this line added and no other applied line still needs
	//! \return how many entries were taken out
	protected static int RemoveLine(string line)
	{
		array<ResourceName> lineAdded = s_mLineAdded.Get(line);
		s_mLineAdded.Remove(line);
		int separator = line.IndexOf("|");
		if (!lineAdded || separator < 1)
			return 0;

		string targetKey = line.Substring(0, separator);
		SCR_Faction target = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey(targetKey));
		SCR_EntityCatalog targetCatalog;
		if (target)
			targetCatalog = target.GetFactionEntityCatalogOfType(EEntityCatalogType.ITEM, false);

		int taken;
		foreach (ResourceName prefab : lineAdded)
		{
			string key = targetKey + "|" + prefab;
			int count = s_mAddedBy.Get(key) - 1;
			if (count > 0)
			{
				s_mAddedBy.Set(key, count);
				continue;
			}

			s_mAddedBy.Remove(key);
			if (!targetCatalog || !targetCatalog.QM_RemoveSharedEntry(prefab))
				continue;

			taken++;
			QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
			if (!info)
				continue;

			info.m_aFactions.RemoveItem(targetKey);
			if (s_WasUncatalogued.Contains(prefab) && info.m_aFactions.IsEmpty())
				info.m_bCatalogued = false;
		}

		return taken;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false (and a warning) if the entry names nothing usable
	protected static bool Resolve(string entry, notnull FactionManager factionManager, notnull QM_ItemDatabase database, notnull array<SCR_EntityCatalogEntry> outEntries)
	{
		bool withAmmo = true;
		if (entry.EndsWith(NO_AMMO))
		{
			withAmmo = false;
			entry = entry.Substring(0, entry.Length() - NO_AMMO.Length());
		}

		// One prefab
		if (entry.Contains("/") || entry.EndsWith(".et"))
		{
			SCR_EntityCatalogEntry catalogEntry = FindArsenalEntry(entry, database);
			if (!catalogEntry)
			{
				QM_Log.Warn("Arsenal", "QM_ExtraItems_Invalid", string.Format("'%1' is in no arsenal catalog and cannot be added yet", entry));
				return false;
			}

			outEntries.Insert(catalogEntry);
			if (withAmmo)
				AddMatchingAmmo(entry, outEntries, null, database);

			return true;
		}

		// A faction's arsenal, whole or one category
		string sourceKey = entry;
		string category;
		int separator = entry.IndexOf(":");
		if (separator > 0)
		{
			sourceKey = entry.Substring(0, separator);
			category = entry.Substring(separator + 1, entry.Length() - separator - 1);
			category.ToLower();
			if (!QM_ItemCategory.IsKnown(category))
			{
				QM_Log.Warn("Arsenal", "QM_ExtraItems_Invalid", string.Format("'%1': unknown category '%2'", entry, category));
				return false;
			}
		}

		SCR_EntityCatalog sourceCatalog = SourceCatalog(sourceKey, factionManager, database);
		if (!sourceCatalog)
		{
			QM_Log.Warn("Arsenal", "QM_ExtraItems_Invalid", string.Format("'%1': faction '%2' is neither in this mission nor in the editor faction manager of the loaded mods", entry, sourceKey));
			return false;
		}

		array<SCR_EntityCatalogEntry> entries = {};
		sourceCatalog.GetEntityListWithData(SCR_ArsenalItem, entries);
		foreach (SCR_EntityCatalogEntry catalogEntry : entries)
		{
			// The identity item stays with its faction (GetIdentityItemForCharacter takes the first one it finds)
			if (catalogEntry.GetEntityDataOfType(SCR_EntityCatalogIdentityItemData))
				continue;

			if (!category.IsEmpty())
			{
				QM_ItemInfo info = database.Find(catalogEntry.GetPrefab());
				if (!info || info.m_sCategory != category)
					continue;
			}

			outEntries.Insert(catalogEntry);
		}

		if (withAmmo)
			AddMatchingAmmo(entry, outEntries, sourceCatalog, database);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds the magazines that fit the wells of the weapons in outEntries. They come from the source catalog if there is
	//! one (a faction entry), otherwise from every catalog the item database knows (a single prefab).
	protected static void AddMatchingAmmo(string entry, notnull array<SCR_EntityCatalogEntry> outEntries, SCR_EntityCatalog sourceCatalog, notnull QM_ItemDatabase database)
	{
		set<string> wells = new set<string>();
		set<ResourceName> listed = new set<ResourceName>();
		foreach (SCR_EntityCatalogEntry catalogEntry : outEntries)
		{
			listed.Insert(catalogEntry.GetPrefab());
			QM_ItemInfo info = database.Find(catalogEntry.GetPrefab());
			if (!info || !QM_ItemDatabase.IsFirearm(info.m_sCategory))
				continue;

			foreach (string well : info.m_aWells)
				wells.Insert(well);
		}

		if (wells.IsEmpty())
			return;

		int added;
		if (sourceCatalog)
		{
			array<SCR_EntityCatalogEntry> candidates = {};
			sourceCatalog.GetEntityListWithData(SCR_ArsenalItem, candidates);
			foreach (SCR_EntityCatalogEntry candidate : candidates)
			{
				if (!listed.Contains(candidate.GetPrefab()) && FitsWells(database.Find(candidate.GetPrefab()), wells))
				{
					listed.Insert(candidate.GetPrefab());
					outEntries.Insert(candidate);
					added++;
				}
			}
		}
		else
		{
			array<QM_ItemInfo> items = {};
			database.GetItems(items);
			foreach (QM_ItemInfo item : items)
			{
				if (listed.Contains(item.m_sPrefab) || !FitsWells(item, wells))
					continue;

				SCR_EntityCatalogEntry ammoEntry = FindArsenalEntry(item.m_sPrefab, database);
				if (ammoEntry)
				{
					listed.Insert(item.m_sPrefab);
					outEntries.Insert(ammoEntry);
					added++;
				}
			}
		}

		if (added > 0)
			QM_Log.Info("Arsenal", "QM_ExtraItems_Added", string.Format("'%1' brings %2 matching ammo items", entry, added));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FitsWells(QM_ItemInfo info, notnull set<string> wells)
	{
		if (!info || info.m_sCategory != QM_ItemCategory.AMMO)
			return false;

		foreach (string well : info.m_aWells)
		{
			if (wells.Contains(well))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The mission's catalog of the faction, or one built from the editor faction manager (QM_FactionCatalogs);
	//! items of a built catalog are added to the item database, so "faction:category" can sort them
	protected static SCR_EntityCatalog SourceCatalog(string factionKey, notnull FactionManager factionManager, notnull QM_ItemDatabase database)
	{
		bool inMission = factionManager.GetFactionByKey(factionKey) != null;
		SCR_EntityCatalog catalog = QM_FactionCatalogs.GetItemCatalog(factionKey);
		if (catalog && !inMission)
			database.AddForeignCatalog(catalog);

		return catalog;
	}

	//------------------------------------------------------------------------------------------------
	//! The catalog entry of the prefab that carries arsenal data: the general item catalog, then the item catalog of
	//! each faction of the mission, then the editor factions. GetEntryWithPrefabFromAnyCatalog
	//! (SCR_EntityCatalogManagerComponent.c:258-310) returns the first entry whatever its data, and vanilla lists many
	//! items twice: the GP-25 sits without arsenal data in the US inventory catalog
	//! (InventoryItems_EntityCatalog_US.conf:1872, SCR_NonArsenalItemCostCatalogData), so it could never be added.
	protected static SCR_EntityCatalogEntry FindArsenalEntry(ResourceName prefab, notnull QM_ItemDatabase database)
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		if (catalogs)
		{
			// GetEntityCatalogOfType (SCR_EntityCatalogManagerComponent.c:54), GetFactionEntityCatalogOfType (:79-110)
			SCR_EntityCatalog general = catalogs.GetEntityCatalogOfType(EEntityCatalogType.ITEM, false);
			SCR_EntityCatalogEntry found = ArsenalEntryIn(general, prefab);
			if (found)
				return found;

			FactionManager factionManager = GetGame().GetFactionManager();
			array<Faction> factions = {};
			if (factionManager)
				factionManager.GetFactionsList(factions);

			foreach (Faction faction : factions)
			{
				SCR_Faction scrFaction = SCR_Faction.Cast(faction);
				if (!scrFaction)
					continue;

				found = ArsenalEntryIn(catalogs.GetFactionEntityCatalogOfType(EEntityCatalogType.ITEM, scrFaction, false), prefab);
				if (found)
					return found;
			}
		}

		SCR_EntityCatalogEntry editorEntry = FindInEditorFactions(prefab, database);
		if (editorEntry && editorEntry.GetEntityDataOfType(SCR_ArsenalItem))
			return editorEntry;

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_EntityCatalogEntry ArsenalEntryIn(SCR_EntityCatalog catalog, ResourceName prefab)
	{
		if (!catalog)
			return null;

		SCR_EntityCatalogEntry entry = catalog.GetEntryWithPrefab(prefab);
		if (entry && entry.GetEntityDataOfType(SCR_ArsenalItem))
			return entry;

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A single prefab no catalog of the mission lists: look in the item catalogs of the editor factions
	protected static SCR_EntityCatalogEntry FindInEditorFactions(ResourceName prefab, notnull QM_ItemDatabase database)
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		array<string> keys = {};
		QM_FactionCatalogs.GetEditorFactionKeys(keys);
		foreach (string key : keys)
		{
			if (factionManager.GetFactionByKey(key))
				continue;

			SCR_EntityCatalog catalog = SourceCatalog(key, factionManager, database);
			if (!catalog)
				continue;

			SCR_EntityCatalogEntry entry = catalog.GetEntryWithPrefab(prefab);
			if (entry)
				return entry;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool AreCatalogsReady()
	{
		if (!SCR_EntityCatalogManagerComponent.GetInstance() || !GetGame().GetFactionManager())
			return false;

		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (scrFaction && !scrFaction.QM_IsCatalogReady())
				return false;
		}

		return true;
	}
}
