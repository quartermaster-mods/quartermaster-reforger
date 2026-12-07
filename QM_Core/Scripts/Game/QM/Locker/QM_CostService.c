//! Cost modes of 1.9.0 (design: Loadout locker and cost modes): free, and auto = Conflict detected
//! (SCR_GameModeCampaign): vanilla supply cost taken from the stock in range of the locker; otherwise free.
class QM_CostService
{
	//! Same floor as vanilla (SCR_ArsenalManagerComponent.LOADOUT_MINIMUM_SUPPLY_COST)
	protected static const int MINIMUM_COST = 1;

	//------------------------------------------------------------------------------------------------
	//! \return true if the current cost mode charges supplies
	static bool IsCharging()
	{
		string mode = QM_Config.Get().m_sCostMode;
		if (mode == "free")
			return false;

		// auto
		return SCR_GameModeCampaign.Cast(GetGame().GetGameMode()) != null;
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
	//! Supply stock the locker pays from: its own consumer if it has one (added by an admin or another mod),
	//! otherwise in Conflict the base whose radius the locker stands in, if it belongs to the player's faction.
	//! The base consumer is the one its arsenals use (SCR_CampaignMilitaryBaseComponent.GetSupplies, .c:2009).
	static SCR_ResourceConsumer FindStock(IEntity locker, Faction playerFaction)
	{
		if (!locker)
			return null;

		SCR_ResourceComponent own = SCR_ResourceComponent.FindResourceComponent(locker);
		if (own)
		{
			SCR_ResourceConsumer ownConsumer = own.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);
			if (ownConsumer)
				return ownConsumer;
		}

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
