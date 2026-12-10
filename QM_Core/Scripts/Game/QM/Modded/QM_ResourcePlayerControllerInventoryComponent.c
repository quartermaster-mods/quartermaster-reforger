//! Server-side take check for arsenal crates (design: Arsenal whitelist, Enforcement).
//! Every arsenal take of the inventory menu ends in RpcAsk_ArsenalRequestItem_
//! (SCR_InventoryMenuUI.c:4256, 4292, 4398, 4427, 4454 -> SCR_ResourcePlayerControllerInventoryComponent.c:391).
//! The override was proven on a dedicated server in M1 (Gate 1).
modded class SCR_ResourcePlayerControllerInventoryComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void RpcAsk_ArsenalRequestItem_(RplId resourceComponentRplId, RplId storageComponentRplId, ResourceName resourceNameItem, EResourceType resourceType)
	{
		if (QM_TakeCheck.IsRefused(SCR_PlayerController.Cast(GetOwner()), resourceComponentRplId, resourceNameItem))
			return;

		SCR_ArsenalComponent.QM_SetRequestFaction(QM_PlayerFaction());
		super.RpcAsk_ArsenalRequestItem_(resourceComponentRplId, storageComponentRplId, resourceNameItem, resourceType);
		SCR_ArsenalComponent.QM_SetRequestFaction(null);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ResourcePlayerControllerInventoryComponent.c:582; refunds price the item by the arsenal's faction as well
	override protected void RpcAsk_ArsenalRefundItem_(RplId resourceComponentRplId, RplId inventoryItemRplId, EResourceType resourceType)
	{
		SCR_ArsenalComponent.QM_SetRequestFaction(QM_PlayerFaction());
		super.RpcAsk_ArsenalRefundItem_(resourceComponentRplId, inventoryItemRplId, resourceType);
		SCR_ArsenalComponent.QM_SetRequestFaction(null);
	}

	//------------------------------------------------------------------------------------------------
	protected Faction QM_PlayerFaction()
	{
		PlayerController controller = PlayerController.Cast(GetOwner());
		if (!controller)
			return null;

		return SCR_FactionManager.SGetPlayerFaction(controller.GetPlayerId());
	}
}

//! Decides whether a player may take an item from an arsenal: the role's rules (QM_RuleEngine), refused takes are
//! named to the player. The inventory guard checks the same rules for items that arrive any other way.
class QM_TakeCheck
{
	//------------------------------------------------------------------------------------------------
	static bool IsRefused(SCR_PlayerController controller, RplId resourceComponentRplId, ResourceName item)
	{
		if (!controller || QM_Config.Get().m_sArsenalGuard == QM_Config.GUARD_OFF)
			return false;

		int playerId = controller.GetPlayerId();
		IEntity character = controller.GetControlledEntity();
		if (!character)
			return false;

		string reason;
		int max = -1;
		bool allowed = QM_RuleEngine.IsAllowed(playerId, character, item, reason);
		if (allowed && !QM_RuleEngine.ExceedsMax(playerId, character, item, 1, reason, max))
		{
			QM_InventoryGuard.NoteArsenalTake(playerId, item);
			return false;
		}

		bool refuse = QM_Config.Get().m_sArsenalGuard == QM_Config.GUARD_REMOVE;
		string verb = "would refuse (arsenal.guard=log)";
		if (refuse)
			verb = "refuses";

		QM_Log.Info("Arsenal", "QM_Arsenal_Blocked", string.Format("player %1: %2 taking %3: %4", playerId, verb, FilePath.StripPath(item), reason));
		if (!refuse)
			return false;

		if (allowed)
			QM_LockerService.Notify(playerId, "QM_Arsenal_Max", NameOf(item), max.ToString());
		else
			QM_LockerService.Notify(playerId, "QM_Arsenal_Blocked", NameOf(item));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Display name from the item's catalog entry (SCR_EntityCatalogEntry.GetEntityUiInfo, :74), else the file name
	protected static string NameOf(ResourceName item)
	{
		SCR_EntityCatalogEntry entry;
		SCR_EntityCatalogManagerComponent catalogManager = SCR_EntityCatalogManagerComponent.GetInstance();
		if (catalogManager)
			entry = catalogManager.GetEntryWithPrefabFromAnyCatalog(EEntityCatalogType.ITEM, item);

		if (entry && entry.GetEntityUiInfo() && !entry.GetEntityUiInfo().GetName().IsEmpty())
			return entry.GetEntityUiInfo().GetName();

		return FilePath.StripExtension(FilePath.StripPath(item));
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
