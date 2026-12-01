//! Server-side take check for arsenal crates (design: Arsenal whitelist, Enforcement).
//! Every arsenal take of the inventory menu ends in RpcAsk_ArsenalRequestItem_
//! (SCR_InventoryMenuUI.c:4256, 4292, 4398, 4427, 4454 -> SCR_ResourcePlayerControllerInventoryComponent.c:391).
//! M1 prototype rule: machine guns are refused, to prove the override takes effect on the server.
modded class SCR_ResourcePlayerControllerInventoryComponent
{
	//------------------------------------------------------------------------------------------------
	// TODO(verify-api): M1 checks that overriding this RplRpc method takes effect on a dedicated server.
	override protected void RpcAsk_ArsenalRequestItem_(RplId resourceComponentRplId, RplId storageComponentRplId, ResourceName resourceNameItem, EResourceType resourceType)
	{
		if (QM_TakeCheck.IsRefused(SCR_PlayerController.Cast(GetOwner()), resourceComponentRplId, resourceNameItem))
			return;

		super.RpcAsk_ArsenalRequestItem_(resourceComponentRplId, storageComponentRplId, resourceNameItem, resourceType);
	}
}

//! Decides whether a player may take an item from an arsenal. M1: fixed test rule; M4: role rule profiles.
class QM_TakeCheck
{
	//! M1 prototype rule, removed in M4
	protected static const bool M1_REFUSE_MACHINE_GUNS = true;

	//------------------------------------------------------------------------------------------------
	static bool IsRefused(SCR_PlayerController controller, RplId resourceComponentRplId, ResourceName item)
	{
		if (!M1_REFUSE_MACHINE_GUNS)
			return false;

		SCR_ArsenalItem arsenalItem = FindArsenalItem(resourceComponentRplId, item);
		if (!arsenalItem || arsenalItem.GetItemType() != SCR_EArsenalItemType.MACHINE_GUN)
			return false;

		int playerId;
		if (controller)
			playerId = controller.GetPlayerId();

		QM_Log.Info("Arsenal", "QM_Arsenal_Blocked", string.Format("player %1, item %2 (M1 test rule: no machine guns)", playerId, FilePath.StripPath(item)));
		return true;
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
