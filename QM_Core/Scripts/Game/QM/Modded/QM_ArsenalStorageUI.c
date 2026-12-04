//! Measures how long an arsenal crate takes to show its items on the client (M4, crate size with extra items).
//! GetAllItems resolves one preview entity per offered prefab (SCR_InventoryOpenedStorageArsenalUI.c:22-26);
//! Refresh then builds one slot per item. Both run on the opening machine only.
modded class SCR_InventoryOpenedStorageArsenalUI
{
	protected int m_iQM_LastItemCount;
	protected int m_iQM_LastPreviewMs;

	//------------------------------------------------------------------------------------------------
	override void GetAllItems(out notnull array<IEntity> pItemsInStorage, BaseInventoryStorageComponent pStorage = null)
	{
		int start = System.GetTickCount();
		super.GetAllItems(pItemsInStorage, pStorage);
		if (pStorage)
			return;

		m_iQM_LastItemCount = pItemsInStorage.Count();
		m_iQM_LastPreviewMs = System.GetTickCount() - start;
	}

	//------------------------------------------------------------------------------------------------
	override void Refresh()
	{
		int start = System.GetTickCount();
		m_iQM_LastItemCount = -1;
		super.Refresh();
		if (m_iQM_LastItemCount < 0)
			return;

		string crate = "?";
		string faction = "-";
		if (m_Storage && m_Storage.GetOwner())
		{
			crate = FilePath.StripPath(m_Storage.GetOwner().GetPrefabData().GetPrefabName());
			SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(m_Storage.GetOwner().FindComponent(SCR_ArsenalComponent));
			if (arsenal && arsenal.GetAssignedFaction())
				faction = arsenal.GetAssignedFaction().GetFactionKey();
		}

		QM_Log.Info("Arsenal", "QM_Arsenal_Opened", string.Format("%1 (faction %2): %3 items, previews %4 ms, crate view %5 ms",
			crate, faction, m_iQM_LastItemCount, m_iQM_LastPreviewMs, System.GetTickCount() - start));
	}
}
