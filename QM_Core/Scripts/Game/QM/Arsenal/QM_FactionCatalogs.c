//! Item catalogs of factions that are not part of the mission (QM_ExtraItems sources).
//! Mods add their factions to the editor faction manager prefab (RHS overrides FactionManager_Editor.et), so QM reads
//! the faction list from that prefab and builds only the item catalog of the faction asked for, as its own instance:
//! the faction itself is never added to the mission. Containers are read as in
//! SCR_BIKIFactionAssetsExportPlugin.c:99/246/254 ("FactionKey", "m_aEntityCatalogs", "m_eEntityCatalogType") and
//! instantiated with BaseContainerTools.CreateInstanceFromContainer (as SCR_PrefabPreviewEntity.c:117 does for
//! sub-containers). Catalogs of the same type are merged and initialised like vanilla does for a faction
//! (SCR_EntityCatalogManagerComponent.c:677-697). Built on demand, once per machine.
class QM_FactionCatalogs
{
	static const ResourceName EDITOR_FACTION_MANAGER = "{4A188E44289B9A50}Prefabs/MP/Managers/Factions/FactionManager_Editor.et";

	//! Keeps the built catalogs alive: target catalogs share their entries (SCR_EntityCatalog.QM_AddSharedEntry)
	protected static ref map<string, ref SCR_EntityCatalog> s_mCatalogs;
	protected static ref map<string, BaseContainer> s_mFactionContainers;
	//! The containers live as long as their resource is loaded
	protected static ref Resource s_EditorFactionManager;

	//------------------------------------------------------------------------------------------------
	//! \return the item catalog of the faction: the mission's own if the faction is in the mission, otherwise one
	//! built from the editor faction manager prefab; null if neither knows the faction key
	static SCR_EntityCatalog GetItemCatalog(string factionKey)
	{
		return GetCatalog(factionKey, EEntityCatalogType.ITEM);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the faction's catalog of that type (ITEM, CHARACTER), as GetItemCatalog
	static SCR_EntityCatalog GetCatalog(string factionKey, EEntityCatalogType type)
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		if (factionManager)
		{
			SCR_Faction faction = SCR_Faction.Cast(factionManager.GetFactionByKey(factionKey));
			if (faction)
				return faction.GetFactionEntityCatalogOfType(type, false);
		}

		if (!s_mCatalogs)
			s_mCatalogs = new map<string, ref SCR_EntityCatalog>();

		string cacheKey = typename.EnumToString(EEntityCatalogType, type) + ":" + factionKey;
		SCR_EntityCatalog catalog;
		if (s_mCatalogs.Find(cacheKey, catalog))
			return catalog;

		catalog = BuildCatalog(factionKey, type);
		s_mCatalogs.Insert(cacheKey, catalog);
		return catalog;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the keys of all factions the editor faction manager prefab lists
	static int GetEditorFactionKeys(notnull out array<string> outKeys)
	{
		outKeys.Clear();
		ReadFactionContainers();
		foreach (string key, BaseContainer container : s_mFactionContainers)
			outKeys.Insert(key);

		// Map order is not defined: sorted, so server and clients list the factions alike
		outKeys.Sort();
		return outKeys.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_EntityCatalog BuildCatalog(string factionKey, EEntityCatalogType wanted)
	{
		ReadFactionContainers();
		BaseContainer factionContainer = s_mFactionContainers.Get(factionKey);
		if (!factionContainer)
			return null;

		BaseContainerList catalogContainers = factionContainer.GetObjectArray("m_aEntityCatalogs");
		if (!catalogContainers)
			return null;

		int start = System.GetTickCount();
		SCR_EntityCatalog result;
		for (int i = 0, count = catalogContainers.Count(); i < count; i++)
		{
			BaseContainer catalogContainer = catalogContainers.Get(i);
			EEntityCatalogType type;
			if (!catalogContainer || !catalogContainer.Get("m_eEntityCatalogType", type) || type != wanted)
				continue;

			SCR_EntityCatalog catalog = SCR_EntityCatalog.Cast(BaseContainerTools.CreateInstanceFromContainer(catalogContainer));
			if (!catalog)
				continue;

			if (!result)
				result = catalog;
			else
				result.MergeCatalogs(catalog);
		}

		if (!result)
			return null;

		result.InitCatalog();

		array<SCR_EntityCatalogEntry> entries = {};
		QM_Log.Info("Arsenal", "QM_Items_Scanned", string.Format("%1 catalog of faction %2 (not in this mission) read from the editor faction manager: %3 entries in %4 ms",
			typename.EnumToString(EEntityCatalogType, wanted), factionKey, result.GetEntityList(entries), System.GetTickCount() - start));
		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadFactionContainers()
	{
		if (s_mFactionContainers)
			return;

		s_mFactionContainers = new map<string, BaseContainer>();

		s_EditorFactionManager = Resource.Load(EDITOR_FACTION_MANAGER);
		if (!s_EditorFactionManager || !s_EditorFactionManager.IsValid())
			return;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(s_EditorFactionManager);
		if (!source)
			return;

		BaseContainerList factions = source.GetObjectArray("Factions");
		if (!factions)
			return;

		for (int i = 0, count = factions.Count(); i < count; i++)
		{
			BaseContainer faction = factions.Get(i);
			string key;
			if (faction && faction.Get("FactionKey", key) && !key.IsEmpty())
				s_mFactionContainers.Set(key, faction);
		}
	}
}
