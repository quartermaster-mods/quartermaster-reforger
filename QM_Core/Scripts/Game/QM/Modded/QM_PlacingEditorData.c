//! Adds the editable QM locker and the QM arsenal to the Game Master's content browser without overriding a vanilla config.
//!
//! Placing is index based: the client sends a prefab index (SCR_PlacingEditorComponent.c:392), the server resolves
//! it with GetPrefab (:423), and the content browser stores one UI info per index (SCR_ContentBrowserEditorComponent.c
//! :1465, :1486) and allows only indexes of its filtered list (:121, :288). QM appends its prefab after the vanilla
//! registries (m_Registries, SCR_PlacingEditorComponent.c:11), so every machine computes the same index.
//!
//! Only the Game Master mode gets the locker: it is the only mode that may place characters as players
//! (EditorModeEdit.et m_AllowedPlacingFlags 31; Building has PLACING_ACTION only, Strategy none; EEditorPlacingFlags.c).
modded class SCR_PlacingEditorComponentClass
{
	//! The editable QM locker and the QM arsenal (a vanilla arsenal with the locker), appended in this order
	protected static const ResourceName QM_EDITABLE_LOCKER = "{6D07179F8B04FB04}PrefabsEditable/QM/E_QM_Locker.et";
	protected static const ResourceName QM_EDITABLE_ARSENAL = "{DF7324709DEBABD3}PrefabsEditable/QM/E_QM_Arsenal.et";

	//! null until checked; the QM prefabs this mode appends (none outside the Game Master mode)
	protected ref array<ResourceName> m_aQM_Prefabs;

	//------------------------------------------------------------------------------------------------
	protected array<ResourceName> QM_GetPrefabs()
	{
		if (m_aQM_Prefabs)
			return m_aQM_Prefabs;

		m_aQM_Prefabs = {};
		if (!HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return m_aQM_Prefabs;

		array<ResourceName> candidates = {QM_EDITABLE_LOCKER, QM_EDITABLE_ARSENAL};
		foreach (ResourceName prefab : candidates)
		{
			//--- Another mod or a config may already register it; then vanilla handles it
			bool registered;
			foreach (SCR_PlaceableEntitiesRegistry registry : m_Registries)
			{
				if (registry.GetPrefabs().Contains(prefab))
				{
					registered = true;
					break;
				}
			}

			if (registered)
				continue;

			Resource resource = Resource.Load(prefab);
			if (!resource || !resource.IsValid())
			{
				QM_Log.Warn("Editor", "QM_Editor_PrefabMissing", "editable prefab " + prefab + " not found, the Game Master cannot place it");
				continue;
			}

			m_aQM_Prefabs.Insert(prefab);
		}

		QM_Log.Info("Editor", "QM_Editor_LockerPlaceable", string.Format("the Game Master can place %1 QM prefabs from index %2", m_aQM_Prefabs.Count(), m_iPrefabCount));
		return m_aQM_Prefabs;
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName GetPrefab(int index)
	{
		int own = index - super.CountPrefabs();
		array<ResourceName> prefabs = QM_GetPrefabs();
		if (own >= 0 && own < prefabs.Count())
			return prefabs[own];

		return super.GetPrefab(index);
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabID(ResourceName prefab)
	{
		int id = super.GetPrefabID(prefab);
		if (id != -1)
			return id;

		int own = QM_GetPrefabs().Find(prefab);
		if (own < 0)
			return -1;

		return super.CountPrefabs() + own;
	}

	//------------------------------------------------------------------------------------------------
	override int CountPrefabs()
	{
		return super.CountPrefabs() + QM_GetPrefabs().Count();
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabs(out notnull array<ResourceName> outPrefabs, bool onlyExposed = false)
	{
		super.GetPrefabs(outPrefabs, onlyExposed);
		outPrefabs.InsertAll(QM_GetPrefabs());
		return outPrefabs.Count();
	}
}
