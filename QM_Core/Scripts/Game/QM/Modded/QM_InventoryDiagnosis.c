//! M4 diagnosis for the inventory guard: logs on the server every item that lands in a player's inventory and
//! whether the player's faction arsenal lists it. Loadout mods such as Bacon Loadout Editor spawn items themselves
//! and skip the vanilla take check (RpcAsk_ArsenalRequestItem_), so the guard has to act on the inventory.
//! OnItemAdded runs after the server completed an insert or move (InventoryStorageManagerComponent.c:115-116);
//! SCR_InventoryStorageManagerComponent overrides it at SCR_InventoryStorageManagerComponent.c:531.
//! Temporary: removed or turned into the guard once the test shows which paths it sees.
modded class SCR_InventoryStorageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void OnItemAdded(BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		super.OnItemAdded(storageOwner, item);

		// TODO(verify-api): the comment at InventoryStorageManagerComponent.c:115 says "performed locally after server
		// completed"; the test shows whether it also runs on the dedicated server
		if (!item || !Replication.IsServer())
			return;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(GetOwner());
		if (playerId <= 0)
			return;

		QM_InventoryDiagnosis.LogReceived(playerId, GetOwner(), storageOwner, item);
	}
}

//------------------------------------------------------------------------------------------------
class QM_InventoryDiagnosis
{
	//------------------------------------------------------------------------------------------------
	static void LogReceived(int playerId, IEntity character, BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		ResourceName prefab = PrefabOf(item);

		string target = "?";
		if (storageOwner && storageOwner.GetOwner())
		{
			if (storageOwner.GetOwner() == character)
				target = "character";
			else
				target = FilePath.StripPath(PrefabOf(storageOwner.GetOwner()));
		}

		SCR_Faction faction;
		// Characters carry SCR_CharacterFactionAffiliationComponent, which is no SCR_FactionAffiliationComponent;
		// both derive from FactionAffiliationComponent (SCR_CharacterFactionAffiliationComponent.c:6, SCR_FactionAffiliationComponent.c:10)
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(character.FindComponent(FactionAffiliationComponent));
		if (affiliation)
			faction = SCR_Faction.Cast(affiliation.GetAffiliatedFaction());

		string factionKey = "-";
		if (faction)
			factionKey = faction.GetFactionKey();

		string category = "-";
		QM_ItemInfo info = QM_ItemDatabase.Get().Find(prefab);
		if (info)
			category = info.m_sCategory;

		QM_Log.Info("Arsenal", "QM_Item_Received", string.Format("player %1 got %2 [%3] into %4; in %5 arsenal: %6",
			playerId, FilePath.StripPath(prefab), category, target, factionKey, IsInArsenal(prefab, faction)));
	}

	//------------------------------------------------------------------------------------------------
	//! Same lookup as the vanilla take check: faction catalog, else the general catalog
	//! (SCR_ResourcePlayerControllerInventoryComponent.c:473, QM_TakeCheck.FindArsenalItem)
	static bool IsInArsenal(ResourceName prefab, SCR_Faction faction)
	{
		SCR_EntityCatalogManagerComponent catalogManager = SCR_EntityCatalogManagerComponent.GetInstance();
		if (!catalogManager || prefab.IsEmpty())
			return false;

		SCR_EntityCatalogEntry entry;
		if (faction)
			entry = catalogManager.GetEntryWithPrefabFromGeneralOrFactionCatalog(EEntityCatalogType.ITEM, prefab, faction);
		else
			entry = catalogManager.GetEntryWithPrefabFromCatalog(EEntityCatalogType.ITEM, prefab);

		return entry && entry.GetEntityDataOfType(SCR_ArsenalItem);
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName PrefabOf(IEntity entity)
	{
		if (!entity || !entity.GetPrefabData())
			return ResourceName.Empty;

		return entity.GetPrefabData().GetPrefabName();
	}
}
