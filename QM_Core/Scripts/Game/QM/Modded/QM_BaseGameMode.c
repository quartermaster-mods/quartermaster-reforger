//! Loads the QM server files when the game starts (SCR_BaseGameMode.c:817), so errors show at server start
//! and not at the first locker use. QM needs no component on the game mode prefab and works with any game mode.
modded class SCR_BaseGameMode
{
	//! Extra arsenal items per faction (QM_ExtraItems spec), read by the server, applied on every machine
	[RplProp(onRplName: "QM_OnExtraItemsChanged")]
	protected string m_sQM_ExtraItems;

	//------------------------------------------------------------------------------------------------
	protected void QM_OnExtraItemsChanged()
	{
		QM_ExtraItems.Apply(m_sQM_ExtraItems);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a reloaded whitelist.json brings new extra items to every machine (QM_ExtraItems.Apply adds only
	//! the lines it has not added yet)
	void QM_SetExtraItems_S(string spec)
	{
		if (spec == m_sQM_ExtraItems)
			return;

		m_sQM_ExtraItems = spec;
		QM_ExtraItems.Apply(spec);
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected override void OnGameStart()
	{
		super.OnGameStart();

		if (!IsMaster())
			return;

		QM_Log.Info("Config", "QM_Server_Start", string.Format("Quartermaster on game mode %1", Type()));
		QM_Config.Get();
		QM_LoadoutStore.Get();
		QM_RoleService.PublishRoles();
		QM_SpawnService.Init();
		QM_Radio.Init();
		QM_GroupProvider groups = QM_SourceRegistry.GetGroups();
		if (groups)
			groups.OnGameStart();

		QM_LoadoutApplier.EnsureStorageTypes();
		QM_ItemDatabase.Get();
		QM_RuleStore.WriteStarterFile();
		m_sQM_ExtraItems = QM_ExtraItems.LoadSpec();
		if (!m_sQM_ExtraItems.IsEmpty())
		{
			QM_ExtraItems.Apply(m_sQM_ExtraItems);
			Replication.BumpMe();
		}

		QM_RuleStore.Get();
		QM_LockerStore.Init();
#ifdef QM_SELFTEST
		QM_SelfTest.RunIfRequested();
#endif
	}

	//------------------------------------------------------------------------------------------------
	//! A reconnecting player gets the role lock back in the deploy menu. Registration (SCR_BaseGameMode.c:1003)
	//! comes on every server; the audit (SCR_BaseGameMode.c:846) brings the identity ID on servers with backend.
	protected override void OnPlayerRegistered(int playerId)
	{
		super.OnPlayerRegistered(playerId);

		if (IsMaster())
		{
			QM_RoleService.PublishLocks();
			QM_SpawnService.Publish(playerId);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerAuditSuccess(int iPlayerID)
	{
		super.OnPlayerAuditSuccess(iPlayerID);

		if (IsMaster())
		{
			QM_RoleService.PublishLocks();
			QM_SpawnService.Publish(iPlayerID);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Last step of every spawn on the server (SCR_BaseGameMode.c:1467): from now on the respawn list applies
	override void OnPlayerSpawnFinalize_S(SCR_SpawnRequestComponent requestComponent, SCR_SpawnHandlerComponent handlerComponent, SCR_SpawnData data, IEntity entity)
	{
		super.OnPlayerSpawnFinalize_S(requestComponent, handlerComponent, data, entity);

		if (IsMaster() && requestComponent)
		{
			QM_SpawnService.OnPlayerSpawned(requestComponent.GetPlayerId());
			QM_FaceService.ApplyAfterSpawn_S(requestComponent.GetPlayerId(), entity);

			// kits.withoutRoles: the loadout as vanilla reads it at SCR_BaseGameMode.c:1478
			SCR_PlayerLoadoutComponent loadoutComp = SCR_PlayerLoadoutComponent.Cast(requestComponent.GetPlayerController().FindComponent(SCR_PlayerLoadoutComponent));
			SCR_BasePlayerLoadout loadout;
			if (loadoutComp)
				loadout = loadoutComp.GetLoadout();

			QM_BaseKit.ApplyWithoutRole(entity, requestComponent.GetPlayerId(), data, loadout);
			// The locker offer depends on the role: send the new one, the client would keep the old one up to 30 s.
			// Sent a moment later: right here the new character may not count as the player's controlled entity yet,
			// and an offer built then came out empty and stayed on the client until the next refresh.
			GetGame().GetCallqueue().CallLater(QM_LockerService.SendOfferToPlayer, 500, false, requestComponent.GetPlayerId());

			// After gear that other mods hand out right after the spawn has arrived
			GetGame().GetCallqueue().CallLater(QM_InventoryGuard.SweepAfterSpawn, 500, false, requestComponent.GetPlayerId(), entity);
		}
	}
}
