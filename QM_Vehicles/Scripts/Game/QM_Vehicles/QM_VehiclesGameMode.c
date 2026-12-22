//! QM Vehicles: reads vehicles.json at game start on the server, so the first depot request does not wait for it
modded class SCR_BaseGameMode
{
	//------------------------------------------------------------------------------------------------
	protected override void OnGameStart()
	{
		super.OnGameStart();
		if (!IsMaster())
			return;

		QM_VehicleRules.Get();
		QM_VehicleStore.Init();
		QM_ConfigReload.GetOnReload().Remove(QM_VehicleRules.OnReload);
		QM_ConfigReload.GetOnReload().Insert(QM_VehicleRules.OnReload);

#ifdef QM_SELFTEST
		QM_VehiclesSelfTest.RunIfRequested();
#endif
	}
}
