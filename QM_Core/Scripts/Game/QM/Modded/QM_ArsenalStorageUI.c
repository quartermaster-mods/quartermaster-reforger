//! Measures how long an arsenal crate takes to list its items on the client (M4, crate size with extra items).
//! Both paths resolve one preview entity per offered prefab and run on the opening machine only:
//! - a crate opened through its action shows in the vicinity panel: SCR_InventoryStorageBaseUI.GetAllItems
//!   (SCR_InventoryStorageBaseUI.c:1457-1491, arsenal branch when pStorage's owner has an SCR_ArsenalComponent);
//!   Refresh calls it again after every take (:834);
//! - a crate opened as a separate storage: SCR_InventoryOpenedStorageArsenalUI.GetAllItems
//!   (SCR_InventoryOpenedStorageArsenalUI.c:4-28, created at SCR_InventoryMenuUI.c:1847).
class QM_ArsenalTiming
{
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

		QM_Log.Info("Arsenal", "QM_Arsenal_Opened", string.Format("%1 (faction %2): %3 items listed in %4 ms", crate, faction, items, ms));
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
		super.GetAllItems(pItemsInStorage, pStorage);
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
		super.GetAllItems(pItemsInStorage, pStorage);
		QM_ArsenalTiming.Log(m_Storage, pItemsInStorage.Count(), System.GetTickCount() - start);
	}
}
