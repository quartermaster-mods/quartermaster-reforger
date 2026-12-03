//! Deploy menu spawn point list: vanilla only checks visibility when it fills the list (SCR_SpawnPointRequestUIComponent.c:157).
//! When the player's spawn rules arrive or change while the menu is open, QM re-checks the list.
modded class SCR_SpawnPointRequestUIComponent
{
	//------------------------------------------------------------------------------------------------
	override void HandlerAttached(Widget w)
	{
		super.HandlerAttached(w);
		QM_SpawnRules.GetOnClientRulesChanged().Insert(QM_OnSpawnRulesChanged);
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerDeattached(Widget w)
	{
		QM_SpawnRules.GetOnClientRulesChanged().Remove(QM_OnSpawnRulesChanged);
		super.HandlerDeattached(w);
	}

	//------------------------------------------------------------------------------------------------
	//! UpdateRelevantSpawnPoints (line 234) needs a faction, so it only runs once the player has one
	protected void QM_OnSpawnRulesChanged()
	{
		if (!m_SpawnPointSelector)
			return;

		PlayerController controller = GetGame().GetPlayerController();
		if (!controller)
			return;

		SCR_PlayerFactionAffiliationComponent affiliation = SCR_PlayerFactionAffiliationComponent.Cast(controller.FindComponent(SCR_PlayerFactionAffiliationComponent));
		if (!affiliation || !affiliation.GetAffiliatedFaction())
			return;

		UpdateRelevantSpawnPoints();
	}
}
