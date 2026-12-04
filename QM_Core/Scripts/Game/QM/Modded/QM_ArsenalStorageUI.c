//! Arsenal crate view on the client (M4): hides what the role may not take and measures how long the crate takes
//! to list its items. Both paths resolve one preview entity per offered prefab and run on the opening machine only:
//! - a crate opened through its action shows in the vicinity panel: SCR_InventoryStorageBaseUI.GetAllItems
//!   (SCR_InventoryStorageBaseUI.c:1457-1491, arsenal branch when pStorage's owner has an SCR_ArsenalComponent);
//!   Refresh calls it again after every take (:834);
//! - a crate opened as a separate storage: SCR_InventoryOpenedStorageArsenalUI.GetAllItems
//!   (SCR_InventoryOpenedStorageArsenalUI.c:4-28, created at SCR_InventoryMenuUI.c:1847).
//! Both take their prefabs from SCR_ArsenalComponent.GetAvailablePrefabs (SCR_InventoryStorageBaseUI.c:1481,
//! SCR_InventoryOpenedStorageArsenalUI.c:22). While a view builds, QM marks it (Begin/End) and the modded
//! GetAvailablePrefabs drops the prefabs the role may not take, before any preview entity or slot widget exists:
//! hidden items cost nothing. Every other caller of GetAvailablePrefabs (server, arsenal storage manager) gets the
//! full list.
class QM_ArsenalTiming
{
	//! Nesting depth of arsenal views being built (the opened-storage view calls the base view)
	protected static int s_iBuilding;
	protected static int s_iHidden;

	//------------------------------------------------------------------------------------------------
	static void Begin()
	{
		if (s_iBuilding == 0)
			s_iHidden = 0;

		s_iBuilding++;
	}

	//------------------------------------------------------------------------------------------------
	static void End()
	{
		if (s_iBuilding > 0)
			s_iBuilding--;
	}

	//------------------------------------------------------------------------------------------------
	//! Called by SCR_ArsenalComponent.GetAvailablePrefabs: removes hidden prefabs while a view builds
	static void Filter(notnull array<ResourceName> prefabs)
	{
		if (s_iBuilding == 0 || !QM_ClientRules.IsHiding())
			return;

		// A view may ask more than once while it builds; the log counts the last list
		s_iHidden = 0;
		for (int i = prefabs.Count() - 1; i >= 0; i--)
		{
			if (!QM_ClientRules.IsAllowed(prefabs[i]))
			{
				prefabs.Remove(i);
				s_iHidden++;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void Log(BaseInventoryStorageComponent storage, int items, int ms)
	{
		string crate = "?";
		string faction = "-";
		if (storage && storage.GetOwner())
		{
			IEntity owner = storage.GetOwner();
			if (owner.GetPrefabData())
				crate = FilePath.StripPath(owner.GetPrefabData().GetPrefabName());

			SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(owner.FindComponent(SCR_ArsenalComponent));
			if (arsenal && arsenal.GetAssignedFaction())
				faction = arsenal.GetAssignedFaction().GetFactionKey();
		}

		QM_Log.Info("Arsenal", "QM_Arsenal_Opened", string.Format("%1 (faction %2): %3 items listed, %4 hidden, in %5 ms", crate, faction, items, s_iHidden, ms));
	}

	//------------------------------------------------------------------------------------------------
	static bool IsArsenal(BaseInventoryStorageComponent storage)
	{
		return storage && storage.GetOwner() && storage.GetOwner().FindComponent(SCR_ArsenalComponent);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_InventoryStorageBaseUI
{
	//------------------------------------------------------------------------------------------------
	override void GetAllItems(out notnull array<IEntity> pItemsInStorage, BaseInventoryStorageComponent pStorage = null)
	{
		if (!QM_ArsenalTiming.IsArsenal(pStorage))
		{
			super.GetAllItems(pItemsInStorage, pStorage);
			return;
		}

		int start = System.GetTickCount();
		QM_ArsenalTiming.Begin();
		super.GetAllItems(pItemsInStorage, pStorage);
		QM_ArsenalTiming.End();
		QM_ArsenalTiming.Log(pStorage, pItemsInStorage.Count(), System.GetTickCount() - start);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_InventoryOpenedStorageArsenalUI
{
	//------------------------------------------------------------------------------------------------
	override void GetAllItems(out notnull array<IEntity> pItemsInStorage, BaseInventoryStorageComponent pStorage = null)
	{
		int start = System.GetTickCount();
		QM_ArsenalTiming.Begin();
		super.GetAllItems(pItemsInStorage, pStorage);
		QM_ArsenalTiming.End();
		QM_ArsenalTiming.Log(m_Storage, pItemsInStorage.Count(), System.GetTickCount() - start);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_ArsenalComponent
{
	//------------------------------------------------------------------------------------------------
	//! SCR_ArsenalComponent.c:302; QM only filters while a client arsenal view builds (QM_ArsenalTiming)
	override bool GetAvailablePrefabs(out notnull array<ResourceName> availablePrefabs)
	{
		bool result = super.GetAvailablePrefabs(availablePrefabs);
		QM_ArsenalTiming.Filter(availablePrefabs);
		return result;
	}
}
