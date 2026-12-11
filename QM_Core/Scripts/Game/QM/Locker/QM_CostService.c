//! Cost modes (design: Loadout locker and cost modes, config cost.mode):
//! - auto (default): in Conflict like conflict, otherwise free (the 1.9.0 behavior)
//! - free: always free
//! - conflict: vanilla supply cost from the Conflict base the locker stands in
//! - supplies: vanilla supply cost from the supply containers in range of the locker (its own resource consumer,
//!   as a vanilla arsenal has, ArsenalBox_Base.et:20-30), in any scenario
//! - fixed: the loadout's own price (cost in loadouts.json), from the supply containers in range like supplies
//! Charging modes are free when the scenario has supplies turned off, as vanilla arsenals are.
class QM_CostService
{
	//! Same floor as vanilla (SCR_ArsenalManagerComponent.LOADOUT_MINIMUM_SUPPLY_COST)
	protected static const int MINIMUM_COST = 1;

	static const string MODE_AUTO = "auto";
	static const string MODE_FREE = "free";
	static const string MODE_CONFLICT = "conflict";
	static const string MODE_SUPPLIES = "supplies";
	static const string MODE_FIXED = "fixed";

	//------------------------------------------------------------------------------------------------
	static bool IsKnownMode(string mode)
	{
		return mode == MODE_AUTO || mode == MODE_FREE || mode == MODE_CONFLICT || mode == MODE_SUPPLIES || mode == MODE_FIXED;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the current cost mode charges supplies
	static bool IsCharging()
	{
		return IsChargingFor(QM_Config.Get().m_sCostMode, IsConflict(), SCR_ResourceSystemHelper.IsGlobalResourceTypeEnabled());
	}

	//------------------------------------------------------------------------------------------------
	//! Mode rule without the game state, for IsCharging and the self-test
	//! \param suppliesEnabled supplies are turned on in the scenario (SCR_ResourceSystemHelper.c:9)
	static bool IsChargingFor(string mode, bool isConflict, bool suppliesEnabled)
	{
		if (mode == MODE_FREE)
			return false;

		if (mode == MODE_AUTO)
			return isConflict;

		return suppliesEnabled;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsConflict()
	{
		return SCR_GameModeCampaign.Cast(GetGame().GetGameMode()) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Price of a loadout in the current mode: fixed takes the loadout's cost (0 = free), every other mode the vanilla cost
	static int GetCost(notnull QM_Loadout loadout, SCR_Faction faction)
	{
		return GetCostFor(QM_Config.Get().m_sCostMode, loadout, faction);
	}

	//------------------------------------------------------------------------------------------------
	static int GetCostFor(string mode, notnull QM_Loadout loadout, SCR_Faction faction)
	{
		if (mode == MODE_FIXED)
			return Math.Max(0, loadout.m_iCost);

		return ComputeModelCost(loadout.GetGear(), faction);
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla supply cost of a loadout model: each item but the character costs what its arsenal entry in the general
	//! or the faction catalog says, as SCR_PlayerArsenalLoadout.ComputeSuppliesCost adds it (SCR_PlayerArsenalLoadout.c:594-620:
	//! SCR_EntityCatalogManagerComponent.GetEntryWithPrefabFromGeneralOrFactionCatalog, SCR_EntityCatalogManagerComponent.c:210;
	//! SCR_ArsenalItem.GetSupplyCost, SCR_ArsenalItem.c:111)
	static int ComputeModelCost(QM_LoadoutModel model, SCR_Faction faction)
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		if (!faction || !model || !catalogs)
			return MINIMUM_COST;

		array<ResourceName> prefabs = {};
		model.GetPrefabs(prefabs);
		float cost;
		foreach (int i, ResourceName prefab : prefabs)
		{
			// Index 0 is the character, which vanilla does not charge (depth 0)
			if (i == 0)
				continue;

			SCR_EntityCatalogEntry entry = catalogs.GetEntryWithPrefabFromGeneralOrFactionCatalog(EEntityCatalogType.ITEM, prefab, faction);
			if (!entry)
				continue;

			SCR_ArsenalItem data = SCR_ArsenalItem.Cast(entry.GetEntityDataOfType(SCR_ArsenalItem));
			if (data)
				cost += data.GetSupplyCost(SCR_EArsenalSupplyCostType.DEFAULT);
		}

		return Math.Max(MINIMUM_COST, Math.Ceil(cost));
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla supply cost of a vanilla loadout string, computed by vanilla (the self-test compares ComputeModelCost to it)
	//! (same steps as SCR_ArsenalManagerComponent.ComputeSuppliesCost, SCR_ArsenalManagerComponent.c:1585)
	static int ComputeCost(string loadout, SCR_Faction faction)
	{
		if (!faction)
			return MINIMUM_COST;

		JsonLoadContext context = new JsonLoadContext(false);
		if (!context.LoadFromString(loadout))
			return MINIMUM_COST;

		SCR_ArsenalPlayerLoadout playerLoadout = new SCR_ArsenalPlayerLoadout();
		context.StartObject(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_KEY);
		SCR_PlayerArsenalLoadout.ComputeSuppliesCost(context, faction, playerLoadout, SCR_EArsenalSupplyCostType.DEFAULT);

		return Math.Max(MINIMUM_COST, Math.Ceil(playerLoadout.suppliesCost));
	}

	//------------------------------------------------------------------------------------------------
	//! Supply stock the locker pays from, by cost mode:
	//! - auto, conflict: the Conflict base whose radius the locker stands in, if it belongs to the player's faction
	//! - supplies: the locker's own resource consumer, which draws from the supply containers in its range
	//! - fixed: like supplies (a Conflict base's depot counts when it is in range)
	static SCR_ResourceConsumer FindStock(IEntity locker, Faction playerFaction)
	{
		if (!locker)
			return null;

		string mode = QM_Config.Get().m_sCostMode;
		if (mode == MODE_SUPPLIES || mode == MODE_FIXED)
			return FindOwnStock(locker);

		return FindBaseStock(locker, playerFaction);
	}

	//------------------------------------------------------------------------------------------------
	//! For the log: the containers a stock draws from, with distance to the locker and their supplies
	//! (SCR_ResourceConsumer.GetContainerQueue, SCR_ResourceConsumer.c:212; queue GetContainerAt, SCR_ResourceContainerQueue.c:131)
	static string DescribeStock(SCR_ResourceConsumer consumer, IEntity locker, Faction playerFaction = null)
	{
		if (!consumer)
			return "no stock";

		SCR_ResourceContainerQueueBase queue = consumer.GetContainerQueue();
		if (!queue)
			return "no container queue";

		string text;
		int count = queue.GetContainerCount();
		for (int i = 0; i < count; i++)
		{
			SCR_ResourceContainer container = queue.GetContainerAt(i);
			if (!container || !container.GetOwner())
				continue;

			IEntity owner = container.GetOwner();
			float distance = -1;
			if (locker)
				distance = vector.Distance(locker.GetOrigin(), owner.GetOrigin());

			string blocked;
			if (consumer.GetOwner() == locker && !IsUsableBy(container, playerFaction))
				blocked = ", other faction";

			text += string.Format(" %1 (%2 m, %3%4)", FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(owner.GetRootParent())), Math.Round(distance), container.GetResourceValue(), blocked);
		}

		return string.Format("%1 container(s):%2", count, text);
	}

	//------------------------------------------------------------------------------------------------
	//! The locker's own consumer (SCR_ResourceComponent on QM_Locker.et, like a vanilla arsenal)
	protected static SCR_ResourceConsumer FindOwnStock(notnull IEntity locker)
	{
		SCR_ResourceComponent own = SCR_ResourceComponent.FindResourceComponent(locker);
		if (!own)
			return null;

		return own.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
	}

	//------------------------------------------------------------------------------------------------
	//! The base consumer is the one the base's arsenals use (SCR_CampaignMilitaryBaseComponent.GetSupplies, .c:2009)
	protected static SCR_ResourceConsumer FindBaseStock(notnull IEntity locker, Faction playerFaction)
	{
		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.Cast(GetGame().GetGameMode());
		if (!campaign || !campaign.GetBaseManager())
			return null;

		SCR_CampaignMilitaryBaseComponent base = campaign.GetBaseManager().FindClosestBase(locker.GetOrigin());
		if (!base)
			return null;

		if (vector.Distance(locker.GetOrigin(), base.GetOwner().GetOrigin()) > base.GetRadius())
			return null;

		if (playerFaction && base.GetFaction() != playerFaction)
			return null;

		SCR_ResourceComponent baseResources = base.GetResourceComponent();
		if (!baseResources)
			return null;

		return baseResources.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a player of this faction may take supplies from a container, the vanilla rule for players
	//! (SCR_ResourceComponent.CanBeUsedByCharacter, SCR_ResourceComponent.c:168): no faction, the same faction,
	//! or a harbor (source base). Needed because the locker itself has no faction: the containers'
	//! own rights then let it draw from every faction's stock (SCR_ResourceContainer.c:243-247).
	static bool IsUsableBy(notnull SCR_ResourceContainer container, Faction playerFaction)
	{
		if (!playerFaction)
			return true;

		SCR_ResourceComponent component = container.GetComponent();
		if (!component)
			return true;

		FactionAffiliationComponent affiliation = component.GetFactionAffiliationComponent();
		if (!affiliation)
			return true;

		Faction stockFaction = affiliation.GetAffiliatedFaction();
		if (!stockFaction || stockFaction == playerFaction)
			return true;

		return affiliation.GetOwner().FindComponent(SCR_CampaignSourceBaseComponent) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! The containers in range of the locker's own consumer that the player may use, refreshed first
	//! like RequestAvailability does (SCR_ResourceConsumer.c:862, SCR_ResourceGrid.UpdateInteractor, SCR_ResourceGrid.c:154)
	//! \return the supplies in these containers
	protected static float CollectUsable(notnull SCR_ResourceConsumer consumer, Faction playerFaction, notnull array<SCR_ResourceContainer> usable)
	{
		GetGame().GetResourceGrid().UpdateInteractor(consumer);

		SCR_ResourceContainerQueueBase queue = consumer.GetContainerQueue();
		if (!queue)
			return 0;

		float total;
		int count = queue.GetContainerCount();
		for (int i = 0; i < count; i++)
		{
			SCR_ResourceContainer container = queue.GetContainerAt(i);
			if (!container || !IsUsableBy(container, playerFaction))
				continue;

			usable.Insert(container);
			total += container.GetResourceValue();
		}

		return total;
	}

	//------------------------------------------------------------------------------------------------
	//! Takes the cost from the supply stock of the locker (FindStock).
	//! \param[out] needed the cost after the stock's buy multiplier
	//! \param[out] available the stock in range, -1 if the locker has no stock at all
	//! \return true if the cost was paid
	static bool TryPay(IEntity locker, Faction playerFaction, int cost, out int needed, out int available)
	{
		needed = cost;
		available = -1;

		SCR_ResourceConsumer consumer = FindStock(locker, playerFaction);
		if (!consumer)
			return false;

		needed = Math.Ceil(cost * consumer.GetBuyMultiplier());

		// The locker's own consumer: only containers of the player's side, taken one by one like
		// SCR_ResourceConsumer.RequestConsumtion (SCR_ResourceConsumer.c:905-921); DecreaseResourceValue
		// passes encapsulated containers on to their encapsulator (SCR_ResourceContainer.c:411-422)
		if (consumer.GetOwner() == locker)
		{
			array<SCR_ResourceContainer> usable = {};
			available = CollectUsable(consumer, playerFaction, usable);
			if (available < needed)
				return false;

			float rest = needed;
			foreach (SCR_ResourceContainer container : usable)
			{
				if (rest <= 0)
					break;

				float used = Math.Min(rest, container.GetResourceValue());
				if (used > 0 && container.DecreaseResourceValue(used))
					rest -= used;
			}

			return rest <= 0;
		}

		available = consumer.GetAggregatedResourceValue();

		if (consumer.RequestAvailability(needed).GetReason() != EResourceReason.SUFFICIENT)
			return false;

		return consumer.RequestConsumtion(needed).GetReason() == EResourceReason.SUFFICIENT;
	}

	//------------------------------------------------------------------------------------------------
	//! Gives supplies back to the stock TryPay took them from (a loadout that was paid but could not be applied).
	//! Same way vanilla refunds arsenal items and fills bases: the DEFAULT supply generator of the stock's
	//! resource component (SCR_ResourcePlayerControllerInventoryComponent.RpcAsk_ArsenalRefundItem_,
	//! SCR_CampaignMilitaryBaseComponent.c:2116).
	//! \return true if the stock took the supplies back
	static bool Refund(IEntity locker, Faction playerFaction, int amount)
	{
		if (amount <= 0)
			return true;

		SCR_ResourceConsumer consumer = FindStock(locker, playerFaction);
		if (!consumer || !consumer.GetComponent())
			return false;

		// The locker's own consumer: back into containers of the player's side that have room
		if (consumer.GetOwner() == locker)
		{
			array<SCR_ResourceContainer> usable = {};
			CollectUsable(consumer, playerFaction, usable);

			float rest = amount;
			foreach (SCR_ResourceContainer container : usable)
			{
				if (rest <= 0)
					break;

				float room = Math.Min(rest, container.GetMaxResourceValue() - container.GetResourceValue());
				if (room > 0 && container.IncreaseResourceValue(room))
					rest -= room;
			}

			return rest <= 0;
		}

		SCR_ResourceGenerator generator = consumer.GetComponent().GetGenerator(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
		return generator && generator.RequestGeneration(amount).GetReason() == EResourceReason.SUFFICIENT;
	}
}
