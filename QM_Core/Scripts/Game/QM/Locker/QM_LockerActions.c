//! M1 prototype: locker actions in the action menu (design: Loadout locker).
//! Both run on the server only; names are fixed English test texts until the string table exists (M2).

//! Captures the user's current gear as the test loadout and writes the string to the log.
class QM_CaptureLoadoutAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		QM_Log.Info("Capture", "QM_Capture_Start", string.Format("authority=%1, user=%2", QM_Authority.IsAuthority(), pUserEntity));
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		string loadout = QM_LoadoutApplier.Capture(pUserEntity);
		if (loadout.IsEmpty())
		{
			QM_Log.Warn("Capture", "QM_Capture_Failed", "could not read the current gear");
			return;
		}

		QM_TestLoadoutStore.Set(loadout);

		array<string> prefabs = {};
		QM_LoadoutApplier.ExtractPrefabs(loadout, prefabs);
		QM_Log.Info("Capture", "QM_Capture_Saved", string.Format("%1 items, captured on %2", prefabs.Count() - 1, SCR_ResourceNameUtils.GetPrefabName(pUserEntity)));
		QM_Log.Info("Capture", "QM_Capture_String", loadout);
	}

	//------------------------------------------------------------------------------------------------
	// M1 diagnostics: shows whether the engine starts and finishes the action
	override void OnActionStart(IEntity pUserEntity)
	{
		QM_Log.Info("Capture", "QM_Diag_ActionStart", string.Format("capture, user=%1", pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		QM_Log.Info("Capture", "QM_Diag_ActionCanceled", string.Format("capture, user=%1", pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = "QM test: capture current gear";
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Applies the stored test loadout to the user.
class QM_LockerSlotAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		QM_Log.Info("Locker", "QM_Locker_Start", string.Format("authority=%1, user=%2", QM_Authority.IsAuthority(), pUserEntity));
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		string report;
		bool applied = QM_LoadoutApplier.Apply(pUserEntity, QM_TestLoadoutStore.Get(), report);
		if (applied)
			QM_Log.Info("Locker", "QM_Locker_Apply", report);
		else
			QM_Log.Warn("Locker", "QM_Locker_ApplyFailed", report);
	}

	//------------------------------------------------------------------------------------------------
	// M1 diagnostics: shows whether the engine starts and finishes the action
	override void OnActionStart(IEntity pUserEntity)
	{
		QM_Log.Info("Locker", "QM_Diag_ActionStart", string.Format("apply, user=%1", pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		QM_Log.Info("Locker", "QM_Diag_ActionCanceled", string.Format("apply, user=%1", pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = "QM test: apply captured loadout";
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}
