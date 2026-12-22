//! Registers QM Muster's providers before QM Core reads sources.* (QM_Api.RegisterProvider: before the game starts)
modded class SCR_BaseGameMode
{
	//------------------------------------------------------------------------------------------------
	protected override void OnGameStart()
	{
		if (IsMaster())
			QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_GROUPS, QM_MusterGroups.ID, new QM_MusterGroups());

		super.OnGameStart();

#ifdef QM_SELFTEST
		if (IsMaster())
			QM_MusterSelfTest.RunIfRequested();
#endif
	}
}
