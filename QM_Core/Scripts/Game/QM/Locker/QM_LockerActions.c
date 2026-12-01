//! M1 prototype: locker actions in the action menu (design: Loadout locker).
//! The work runs on the authority only; names are fixed English test texts until the string table exists (M2).

//! Shared base with M1 diagnostics: logs when the engine asks whether the action may be shown or performed,
//! and when the interaction handler starts or cancels it (SCR_InteractionHandlerComponent.c:176-231).
class QM_LockerActionBase : ScriptedUserAction
{
	protected int m_iLastShown = -1;
	protected int m_iLastPerformable = -1;

	//------------------------------------------------------------------------------------------------
	protected string DiagName()
	{
		return ClassName();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		bool shown = super.CanBeShownScript(user);
		int state = 0;
		if (shown)
			state = 1;

		if (state != m_iLastShown)
		{
			m_iLastShown = state;
			QM_Log.Info("Locker", "QM_Diag_CanBeShown", string.Format("%1 = %2", DiagName(), shown));
		}

		return shown;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		bool performable = super.CanBePerformedScript(user);
		int state = 0;
		if (performable)
			state = 1;

		if (state != m_iLastPerformable)
		{
			m_iLastPerformable = state;
			QM_Log.Info("Locker", "QM_Diag_CanBePerformed", string.Format("%1 = %2, reason '%3'", DiagName(), performable, GetCannotPerformReason()));
		}

		return performable;
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionStart(IEntity pUserEntity)
	{
		QM_Log.Info("Locker", "QM_Diag_ActionStart", string.Format("%1, user=%2", DiagName(), pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		QM_Log.Info("Locker", "QM_Diag_ActionCanceled", string.Format("%1, user=%2", DiagName(), pUserEntity));
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Saves the user's current gear as the test loadout and writes the string to the log.
//! From M2 on this is the admin capture action; players only see the take actions.
class QM_CaptureLoadoutAction : QM_LockerActionBase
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
	override bool GetActionNameScript(out string outName)
	{
		outName = "Capture loadout (QM test)";
		return true;
	}
}

//! Gives the user the stored test loadout.
class QM_LockerSlotAction : QM_LockerActionBase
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
	override bool GetActionNameScript(out string outName)
	{
		outName = "Take loadout (QM test)";
		return true;
	}
}
