//! Lets QM add arsenal entries of other catalogs to a faction's item catalog at runtime (QM_ExtraItems).
//! A catalog finds an entry by prefab through m_mPrefabIndexes (SCR_EntityCatalog.c:236), which the arsenal view
//! (SCR_ArsenalComponent.c:366, via GetFactionArsenalItems) and the server take check
//! (SCR_ResourcePlayerControllerInventoryComponent.c:473) both use, so list and index are all that change.
//! The entry is shared, not copied and not initialised again: it keeps its parent catalog and index
//! (SCR_EntityCatalogEntry.c:278), so vanilla still treats it as another faction's item where it compares parents
//! (refund multiplier, SCR_ArsenalManagerComponent.c:226). GetCatalogEntry(index) lookups are only used for group
//! and spawner catalogs, never for item catalogs.
//! The attribute line repeats vanilla SCR_EntityCatalog.c:180 word for word and must follow it after every Reforger
//! update: without it plain SCR_EntityCatalog configs fail to load ("Unknown class 'SCR_EntityCatalog'": the
//! WEAPONS_TRIPOD and SUPPLY_CONTAINER_ITEM catalogs of US, USSR, FIA and the game mode, 1.9.0 to 1.9.6). The
//! last-compiled modded class decides the attribute, so FORTEX (same line) only hid this when loaded after QM.
[BaseContainerProps(configRoot: true), SCR_BaseContainerCustomEntityCatalogCatalog(EEntityCatalogType, "m_eEntityCatalogType", "m_aEntityEntryList", "m_aMultiLists")]
modded class SCR_EntityCatalog
{
	//------------------------------------------------------------------------------------------------
	//! \return false if the catalog lists the prefab already
	bool QM_AddSharedEntry(notnull SCR_EntityCatalogEntry entry)
	{
		ResourceName prefab = entry.GetPrefab();
		if (prefab.IsEmpty() || m_mPrefabIndexes.Contains(prefab))
			return false;

		m_mPrefabIndexes.Insert(prefab, m_aEntityEntryList.Insert(entry));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes an entry QM added out again (QM_ExtraItems); the prefab index is rebuilt as InitCatalog builds it
	//! (SCR_EntityCatalog.c:612-615). \return false if the catalog does not list the prefab
	bool QM_RemoveSharedEntry(ResourceName prefab)
	{
		int index;
		if (!m_mPrefabIndexes.Find(prefab, index) || !m_aEntityEntryList.IsIndexValid(index))
			return false;

		m_aEntityEntryList.RemoveOrdered(index);
		m_mPrefabIndexes.Clear();
		foreach (int idx, SCR_EntityCatalogEntry entry : m_aEntityEntryList)
			m_mPrefabIndexes.Insert(entry.GetPrefab(), idx);

		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! GetFactionEntityCatalogOfType raises an error before the faction's catalogs are initialised (SCR_Faction.c:669)
modded class SCR_Faction
{
	//------------------------------------------------------------------------------------------------
	bool QM_IsCatalogReady()
	{
		return m_bCatalogInitDone;
	}
}
