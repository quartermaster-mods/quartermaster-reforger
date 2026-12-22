//! Server check of vehicles.json where a player requests an entity from a catalog spawner (vehicle depots and
//! the like): SCR_SpawnerRequestComponent.c:139 calls InitiateSpawn on the server, which spawns through
//! PerformSpawn (SCR_CatalogEntitySpawnerComponent.c:585-601, :929). A refusal sends a QM notice; a spawn is
//! counted against the rule's limit through m_SpawnedEntity (:132, set by PerformSpawn :961).
modded class SCR_CatalogEntitySpawnerComponent
{
	//------------------------------------------------------------------------------------------------
	override void InitiateSpawn(notnull SCR_EntityCatalogEntry entityEntry, int userId, SCR_EntitySpawnerSlotComponent slot)
	{
		QM_VehicleRules rules = QM_VehicleRules.Get();
		if (IsProxy() || rules.m_aRules.IsEmpty())
		{
			super.InitiateSpawn(entityEntry, userId, slot);
			return;
		}

		string factionKey;
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(userId));
		if (character && character.GetFaction())
			factionKey = character.GetFaction().GetFactionKey();

		ResourceName prefab = entityEntry.GetPrefab();
		string key, p1, p2;
		bool allowed = rules.MayRequest(prefab, factionKey, QM_Api.GetRoleId(userId), key, p1, p2);
		QM_Log.Info("Vehicles", "QM_Vehicle_Request", string.Format("player %1 (%2, role '%3') asks for %4: %5", userId, factionKey, QM_Api.GetRoleId(userId), prefab, allowed));
		if (!allowed)
		{
			QM_Log.Info("Vehicles", "QM_Vehicle_Refused", string.Format("player %1 (%2, role '%3'): %4 %5", userId, factionKey, QM_Api.GetRoleId(userId), key, p1));
			QM_LockerService.Notify(userId, key, p1, p2);
			return;
		}

		m_SpawnedEntity = null;
		super.InitiateSpawn(entityEntry, userId, slot);
		if (m_SpawnedEntity)
			rules.Register(m_SpawnedEntity, prefab, factionKey);
	}
}
