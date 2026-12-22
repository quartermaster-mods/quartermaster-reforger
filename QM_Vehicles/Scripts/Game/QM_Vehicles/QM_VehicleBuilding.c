//! Server check of vehicles.json in the building mode of service points (vehicle maintenance and the like), where
//! players place vehicles from the build menu: SCR_CampaignBuildingPlacingEditorComponent.CanPlaceEntityServer
//! (SCR_CampaignBuildingPlacingEditorComponent.c:344) decides on the server, the prefab comes from the registry
//! index (SCR_PlacingEditorComponent.GetPrefab, SCR_PlacingEditorComponent.c:43); placed entities are counted in
//! OnEntityCreatedServer (:197 in the same file). Game Master placement is a different component and stays free.
modded class SCR_CampaignBuildingPlacingEditorComponent
{
	//------------------------------------------------------------------------------------------------
	override protected bool CanPlaceEntityServer(IEntityComponentSource editableEntitySource, out EEditableEntityBudget blockingBudget, bool updatePreview, bool showNotification, int prefabID = -1, int playerID = -1, SCR_EditorPreviewParams params = null)
	{
		if (!super.CanPlaceEntityServer(editableEntitySource, blockingBudget, updatePreview, showNotification, prefabID, playerID, params))
			return false;

		QM_VehicleRules rules = QM_VehicleRules.Get();
		if (rules.m_aRules.IsEmpty() || prefabID < 0)
			return true;

		SCR_PlacingEditorComponentClass prefabData = SCR_PlacingEditorComponentClass.Cast(GetEditorComponentData());
		if (!prefabData)
			return true;

		ResourceName prefab = prefabData.GetPrefab(prefabID);
		int player = QM_PlayerOf(playerID);
		string factionKey = QM_FactionOf(player);
		string roleId = QM_Api.GetRoleId(player);
		string key, p1, p2;
		bool allowed = rules.MayRequest(prefab, factionKey, roleId, key, p1, p2);
		QM_Log.Info("Vehicles", "QM_Vehicle_Request", string.Format("player %1 (%2, role '%3') builds %4: %5", player, factionKey, roleId, prefab, allowed));
		if (allowed)
			return true;

		QM_LockerService.Notify(player, key, p1, p2);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnEntityCreatedServer(array<SCR_EditableEntityComponent> entities)
	{
		super.OnEntityCreatedServer(entities);

		QM_VehicleRules rules = QM_VehicleRules.Get();
		if (rules.m_aRules.IsEmpty() || !entities)
			return;

		string factionKey = QM_FactionOf(QM_PlayerOf(-1));
		foreach (SCR_EditableEntityComponent entity : entities)
		{
			IEntity owner;
			if (entity)
				owner = entity.GetOwnerScripted();

			if (owner && owner.GetPrefabData())
				rules.Register(owner, owner.GetPrefabData().GetPrefabName(), factionKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The player of this building mode (its editor manager) when the caller gives none
	protected int QM_PlayerOf(int playerID)
	{
		if (playerID > 0)
			return playerID;

		SCR_EditorManagerEntity manager = GetManager();
		if (manager)
			return manager.GetPlayerID();

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected string QM_FactionOf(int playerId)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
		if (character && character.GetFaction())
			return character.GetFaction().GetFactionKey();

		return string.Empty;
	}
}
