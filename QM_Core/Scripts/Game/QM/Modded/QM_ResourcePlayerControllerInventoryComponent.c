//! Server-side take check for arsenal crates (design: Arsenal whitelist, Enforcement).
//! Every arsenal take of the inventory menu ends in RpcAsk_ArsenalRequestItem_
//! (SCR_InventoryMenuUI.c:4256, 4292, 4398, 4427, 4454 -> SCR_ResourcePlayerControllerInventoryComponent.c:391).
//! The override was proven on a dedicated server in M1 (Gate 1).
modded class SCR_ResourcePlayerControllerInventoryComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void RpcAsk_ArsenalRequestItem_(RplId resourceComponentRplId, RplId storageComponentRplId, ResourceName resourceNameItem, EResourceType resourceType)
	{
		// M4 diagnosis (QM_InventoryDiagnosis): marks takes that came through a crate, so other paths stand out
		SCR_PlayerController requester = SCR_PlayerController.Cast(GetOwner());
		if (requester)
			QM_Log.Info("Arsenal", "QM_Item_Requested", string.Format("player %1 takes %2 from an arsenal crate", requester.GetPlayerId(), FilePath.StripPath(resourceNameItem)));

		if (QM_TakeCheck.IsRefused(SCR_PlayerController.Cast(GetOwner()), resourceComponentRplId, resourceNameItem))
			return;

		super.RpcAsk_ArsenalRequestItem_(resourceComponentRplId, storageComponentRplId, resourceNameItem, resourceType);
	}
}

//! Decides whether a player may take an item from an arsenal. M4 fills this with the role rule profiles;
//! until then every take is allowed (the M1 test rule that refused machine guns is gone).
class QM_TakeCheck
{
	//------------------------------------------------------------------------------------------------
	static bool IsRefused(SCR_PlayerController controller, RplId resourceComponentRplId, ResourceName item)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Finds the arsenal entry of an item the same way the vanilla RPC does: faction catalog of the arsenal, else the general catalog.
	protected static SCR_ArsenalItem FindArsenalItem(RplId resourceComponentRplId, ResourceName item)
	{
		SCR_EntityCatalogManagerComponent catalogManager = SCR_EntityCatalogManagerComponent.GetInstance();
		if (!catalogManager || !resourceComponentRplId.IsValid())
			return null;

		SCR_ResourceComponent resourceComponent = SCR_ResourceComponent.Cast(Replication.FindItem(resourceComponentRplId));
		if (!resourceComponent || !resourceComponent.GetOwner())
			return null;

		SCR_Faction faction;
		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.FindArsenalComponent(resourceComponent.GetOwner());
		if (arsenal)
			faction = arsenal.GetAssignedFaction();

		SCR_EntityCatalogEntry entry;
		if (faction)
			entry = catalogManager.GetEntryWithPrefabFromGeneralOrFactionCatalog(EEntityCatalogType.ITEM, item, faction);
		else
			entry = catalogManager.GetEntryWithPrefabFromCatalog(EEntityCatalogType.ITEM, item);

		if (!entry)
			return null;

		return SCR_ArsenalItem.Cast(entry.GetEntityDataOfType(SCR_ArsenalItem));
	}
}
