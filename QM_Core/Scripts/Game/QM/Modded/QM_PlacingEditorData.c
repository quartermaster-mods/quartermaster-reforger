//! Adds the editable QM locker to the Game Master's content browser without overriding a vanilla config.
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
	protected static const ResourceName QM_EDITABLE_LOCKER = "{6D07179F8B04FB04}PrefabsEditable/QM/E_QM_Locker.et";

	//! 0 not checked yet, 1 the locker is appended, -1 not for this mode
	protected int m_iQM_LockerState;

	//------------------------------------------------------------------------------------------------
	protected bool QM_HasLocker()
	{
		if (m_iQM_LockerState != 0)
			return m_iQM_LockerState == 1;

		m_iQM_LockerState = -1;
		if (!HasPlacingFlag(EEditorPlacingFlags.CHARACTER_PLAYER))
			return false;

		//--- Another mod or a config may already register it; then vanilla handles it
		foreach (SCR_PlaceableEntitiesRegistry registry : m_Registries)
		{
			if (registry.GetPrefabs().Contains(QM_EDITABLE_LOCKER))
				return false;
		}

		Resource resource = Resource.Load(QM_EDITABLE_LOCKER);
		if (!resource || !resource.IsValid())
		{
			QM_Log.Warn("Editor", "QM_Editor_PrefabMissing", "editable locker " + QM_EDITABLE_LOCKER + " not found, the Game Master cannot place lockers");
			return false;
		}

		m_iQM_LockerState = 1;
		QM_Log.Info("Editor", "QM_Editor_LockerPlaceable", string.Format("the Game Master can place the locker, prefab index %1", m_iPrefabCount));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName GetPrefab(int index)
	{
		if (QM_HasLocker() && index == super.CountPrefabs())
			return QM_EDITABLE_LOCKER;

		return super.GetPrefab(index);
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabID(ResourceName prefab)
	{
		int id = super.GetPrefabID(prefab);
		if (id == -1 && prefab == QM_EDITABLE_LOCKER && QM_HasLocker())
			return super.CountPrefabs();

		return id;
	}

	//------------------------------------------------------------------------------------------------
	override int CountPrefabs()
	{
		if (QM_HasLocker())
			return super.CountPrefabs() + 1;

		return super.CountPrefabs();
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabs(out notnull array<ResourceName> outPrefabs, bool onlyExposed = false)
	{
		super.GetPrefabs(outPrefabs, onlyExposed);
		if (QM_HasLocker())
			outPrefabs.Insert(QM_EDITABLE_LOCKER);

		return outPrefabs.Count();
	}
}
