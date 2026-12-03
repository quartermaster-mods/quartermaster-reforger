//! M4 step 0 probe hook (QM_Probe, only with -qmProbe): logs every item added to a player's inventory.
//! Vanilla: SCR_InventoryStorageManagerComponent.c:531, "performed locally after server completed the Insert/Move".
modded class SCR_InventoryStorageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void OnItemAdded(BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		super.OnItemAdded(storageOwner, item);

		if (QM_Probe.IsActive())
			QM_Probe.OnItemAdded(this, storageOwner, item);
	}
}
