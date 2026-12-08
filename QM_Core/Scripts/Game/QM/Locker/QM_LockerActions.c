//! Locker actions in the action menu (design: Loadout locker). Each locker prefab holds 12 slot actions
//! (m_iSlot 0-11) and one capture action; slots without a loadout are hidden.
//! The decision runs on the authority; the client only shows what the server offered (QM_ClientState).

//! Takes the loadout in slot m_iSlot of the player's offer: "Take loadout: <name>"
class QM_LockerSlotAction : ScriptedUserAction
{
	[Attribute("0", desc: "Slot index, 0 to 11: shows the n-th loadout offered to the player's faction", params: "0 11 1")]
	protected int m_iSlot;

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		// The authority (dedicated server, host or single player) decides with its own data
		if (QM_Authority.IsAuthority())
		{
			array<QM_Loadout> offer = {};
			return QM_LockerService.GetOffer(user, offer, GetOwner()) > m_iSlot;
		}

		QM_ClientState.EnsureOffer(GetOwner());
		return QM_ClientState.GetOfferCount(GetOwner()) > m_iSlot;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		// The server answers a cooldown with a notification; the client greys the entry out and shows the time
		if (QM_Authority.IsAuthority() && !IsLocalUser(user))
			return true;

		int left = QM_ClientState.GetCooldownLeftSec();
		if (left > 0)
		{
			SetCannotPerformReason(QM_Text.Get("QM_Locker_Cooldown", left.ToString()));
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		IEntity locker = GetOwner();
		string id = QM_ClientState.GetOfferId(locker, m_iSlot);
		if (id.IsEmpty())
			outName = QM_Text.Get("QM_Locker_TakeName", QM_ClientState.GetOfferName(locker, m_iSlot));
		else
			outName = QM_Text.Get("QM_Locker_TakeNameId", QM_ClientState.GetOfferName(locker, m_iSlot), id);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		QM_LockerService.Take(pUserEntity, pOwnerEntity, m_iSlot);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocalUser(IEntity user)
	{
		return user && user == SCR_PlayerController.GetLocalControlledEntity();
	}
}

//! Saves the user's current gear as the base kit of the user's role (shown with the capture right and a QM role)
class QM_CaptureBaseKitAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (QM_Authority.IsAuthority())
		{
			int playerId = QM_LockerService.GetPlayerId(user);
			return QM_LockerService.CanCaptureAt(user, GetOwner()) && QM_RoleService.GetRole(playerId);
		}

		QM_ClientState.EnsureOffer(GetOwner());
		return QM_ClientState.CanCapture(GetOwner()) && !QM_ClientState.GetRoleName(GetOwner()).IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = QM_Text.Get("QM_Locker_CaptureBaseKitName", QM_ClientState.GetRoleName(GetOwner()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		QM_LockerService.CaptureBaseKit(pUserEntity, pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Saves the user's current gear as a new loadout (capture.allowed in config.json decides who sees it)
class QM_CaptureLoadoutAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (QM_Authority.IsAuthority())
			return QM_LockerService.CanCaptureAt(user, GetOwner());

		QM_ClientState.EnsureOffer(GetOwner());
		return QM_ClientState.CanCapture(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = QM_Text.Get("QM_Locker_CaptureName");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		QM_LockerService.Capture(pUserEntity, pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! Base of the two admin actions on the loadout the user last took or captured (QM_LockerService.GetEditable):
//! take a loadout, change it at the arsenal, overwrite it; or take it to see it and delete it
class QM_EditLoadoutActionBase : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (QM_Authority.IsAuthority())
			return QM_LockerService.GetEditableAt(user, GetOwner()) != null;

		QM_ClientState.EnsureOffer(GetOwner());
		return !QM_ClientState.GetEditId(GetOwner()).IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}

//! "Overwrite loadout: <name> (<id>)": the user's current gear replaces the loadout. Captures of one role share
//! the name, the ID tells them apart.
class QM_OverwriteLoadoutAction : QM_EditLoadoutActionBase
{
	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = QM_Text.Get("QM_Locker_OverwriteName", QM_ClientState.GetEditName(GetOwner()), QM_ClientState.GetEditId(GetOwner()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		QM_LockerService.Overwrite(pUserEntity, pOwnerEntity);
	}
}

//! "Delete loadout: <name> (<id>)": removes the loadout from loadouts.json
class QM_DeleteLoadoutAction : QM_EditLoadoutActionBase
{
	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = QM_Text.Get("QM_Locker_DeleteName", QM_ClientState.GetEditName(GetOwner()), QM_ClientState.GetEditId(GetOwner()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!QM_Authority.IsAuthority() || !pUserEntity)
			return;

		QM_LockerService.Delete(pUserEntity, pOwnerEntity);
	}
}
