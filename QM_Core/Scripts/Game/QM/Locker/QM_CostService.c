//! Cost modes (design: Loadout locker and cost modes, config cost.mode):
//! - auto (default): in Conflict like conflict, otherwise free (the 1.9.0 behavior)
//! - free: always free
//! - conflict: vanilla supply cost from the Conflict base the locker stands in
//! - supplies: vanilla supply cost from the supply containers in range of the locker (its own resource consumer,
//!   as a vanilla arsenal has, ArsenalBox_Base.et:20-30), in any scenario
//! - fixed: the loadout's own price (cost in loadouts.json), from the base in Conflict, otherwise from the containers in range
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

		return ComputeCost(loadout.m_sData, faction);
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla supply cost of a loadout string, computed before it is applied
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
	//! - fixed: the base in Conflict, otherwise the locker's own consumer
	static SCR_ResourceConsumer FindStock(IEntity locker, Faction playerFaction)
	{
		if (!locker)
			return null;

		string mode = QM_Config.Get().m_sCostMode;
		if (mode == MODE_SUPPLIES || (mode == MODE_FIXED && !IsConflict()))
			return FindOwnStock(locker);

		return FindBaseStock(locker, playerFaction);
	}

	//------------------------------------------------------------------------------------------------
	//! For the log: the containers a stock draws from, with distance to the locker and their supplies
	//! (SCR_ResourceConsumer.GetContainerQueue, SCR_ResourceConsumer.c:212; queue GetContainerAt, SCR_ResourceContainerQueue.c:131)
	static string DescribeStock(SCR_ResourceConsumer consumer, IEntity locker)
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

			text += string.Format(" %1 (%2 m, %3)", FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(owner.GetRootParent())), Math.Round(distance), container.GetResourceValue());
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

		SCR_ResourceGenerator generator = consumer.GetComponent().GetGenerator(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
		return generator && generator.RequestGeneration(amount).GetReason() == EResourceReason.SUFFICIENT;
	}
}
