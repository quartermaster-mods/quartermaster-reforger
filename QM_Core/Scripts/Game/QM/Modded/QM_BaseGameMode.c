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
		QM_LoadoutApplier.EnsureStorageTypes();
		QM_SelfTest.RunIfRequested();
	}
}
