//! Loads the QM server files when the game starts (SCR_BaseGameMode.c:817), so errors show at server start
//! and not at the first locker use. QM needs no component on the game mode prefab and works with any game mode.
modded class SCR_BaseGameMode
{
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
		QM_LoadoutApplier.EnsureStorageTypes();
		QM_SelfTest.RunIfRequested();
		QM_Probe.ScanCatalogs();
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
			QM_SpawnService.OnPlayerSpawned(requestComponent.GetPlayerId());
	}
}
