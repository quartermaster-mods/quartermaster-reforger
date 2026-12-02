//! Cost modes of 9.0.0 (design: Loadout locker and cost modes): free, and auto = Conflict detected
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
	//! Takes the cost from the supply stock in range of the locker, like an arsenal crate does.
	//! \param[out] needed the cost after the stock's buy multiplier
	//! \param[out] available the stock in range
	//! \return true if the cost was paid
	static bool TryPay(IEntity locker, int cost, out int needed, out int available)
	{
		needed = cost;
		available = 0;

		SCR_ResourceComponent resourceComponent;
		if (locker)
			resourceComponent = SCR_ResourceComponent.FindResourceComponent(locker);

		SCR_ResourceConsumer consumer;
		if (resourceComponent)
			consumer = resourceComponent.GetConsumer(EResourceGeneratorID.DEFAULT, EResourceType.SUPPLIES);

		if (!consumer)
		{
			QM_Log.Error("Cost", "QM_Cost_NoStock", "the locker has no supply consumer; the loadout is free. Use the QM_Locker prefab or add a SCR_ResourceComponent with a consumer.");
			return true;
		}

		needed = Math.Ceil(cost * consumer.GetBuyMultiplier());
		available = consumer.GetAggregatedResourceValue();

		if (consumer.RequestAvailability(needed).GetReason() != EResourceReason.SUFFICIENT)
			return false;

		return consumer.RequestConsumtion(needed).GetReason() == EResourceReason.SUFFICIENT;
	}
}
