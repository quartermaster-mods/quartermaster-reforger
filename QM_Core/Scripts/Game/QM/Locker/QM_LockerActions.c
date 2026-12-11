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
		// The authority (dedicated server, host or single player) decides with its own data.
		// With locker.menu on, "Open locker" (QM_LockerMenuAction) replaces the slot actions
		if (QM_Authority.IsAuthority())
		{
			if (QM_Config.Get().m_bLockerMenu)
				return false;

			array<QM_Loadout> offer = {};
			return QM_LockerService.GetOffer(user, offer, GetOwner()) > m_iSlot;
		}

		QM_ClientState.EnsureOffer(GetOwner());
		return !QM_ClientState.IsMenuOn() && QM_ClientState.GetOfferCount(GetOwner()) > m_iSlot;
	}

	//------------------------------------------------------------------------------------------------
	//! Stays performable during the cooldown: the name counts the seconds down and the server answers an early
	//! press with QM_Locker_Cooldown. A disabled action that becomes enabled while the player looks at it keeps
	//! the crossed-out key in the vanilla action menu until the player looks away.
	override bool GetActionNameScript(out string outName)
	{
		IEntity locker = GetOwner();
		string id = QM_ClientState.GetOfferId(locker, m_iSlot);
		if (id.IsEmpty())
			outName = QM_Text.Get("QM_Locker_TakeName", QM_ClientState.GetOfferName(locker, m_iSlot));
		else
			outName = QM_Text.Get("QM_Locker_TakeNameId", QM_ClientState.GetOfferName(locker, m_iSlot), id);

		int left = QM_ClientState.GetCooldownLeftSec();
		if (left > 0)
			outName += " " + QM_Text.Get("QM_Locker_WaitSuffix", left.ToString());

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on the player's machine and asks the server with the loadout the player saw in this slot (name, and ID
	//! for players who get IDs): the server refuses if the offer changed in between (QM_LockerService.TakeChecked),
	//! instead of applying whatever lies in the slot now (Ben, 11 December 2026, package E)
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!pUserEntity || pUserEntity != SCR_PlayerController.GetLocalControlledEntity())
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.QM_RequestTake(pOwnerEntity, m_iSlot, QM_ClientState.GetOfferName(pOwnerEntity, m_iSlot), QM_ClientState.GetOfferId(pOwnerEntity, m_iSlot));
	}

	//------------------------------------------------------------------------------------------------
	//! The take goes to the server by QM_RequestTake, as from the locker menu (SCR_FactionCommanderOpenMapUserAction.c:120)
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}

}

//! "Open locker" (locker.menu in quartermaster.json): opens the locker menu with an item list preview (QM_LockerDialog).
//! Only on the player's own machine; taking from the menu goes to the server as a message.
class QM_LockerMenuAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		if (QM_Authority.IsAuthority())
		{
			// Also without loadouts: the menu then offers the face choice and, to those who may capture, management
			QM_Config config = QM_Config.Get();
			if (!config.m_bLockerMenu)
				return false;

			array<QM_Loadout> offer = {};
			return QM_LockerService.GetOffer(user, offer, GetOwner()) > 0 || config.m_bLockerFaceChoice || QM_LockerService.CanCaptureAt(user, GetOwner());
		}

		QM_ClientState.EnsureOffer(GetOwner());
		if (!QM_ClientState.IsMenuOn())
			return false;

		return QM_ClientState.GetOfferCount(GetOwner()) > 0 || QM_ClientState.IsFaceChoiceOn() || QM_ClientState.CanCapture(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = QM_Text.Get("QM_LockerMenu_Open");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (pUserEntity != SCR_PlayerController.GetLocalControlledEntity())
			return;

		QM_LockerDialog.Open(pOwnerEntity);
	}

	//------------------------------------------------------------------------------------------------
	//! Opens a menu: nothing to run on the server (as SCR_FactionCommanderOpenMapUserAction.c:120)
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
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

//! Saves the user's current gear as a new loadout (capture.allowed in quartermaster.json decides who sees it)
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
	//! Opens the name dialog on the user's machine; saving goes to the server with the name (QM_RequestCapture)
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (pUserEntity != SCR_PlayerController.GetLocalControlledEntity())
			return;

		QM_CaptureDialog.Open(pOwnerEntity, pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	//! Opens a dialog: nothing to run on the server (as SCR_FactionCommanderOpenMapUserAction.c:120)
	override bool HasLocalEffectOnlyScript()
	{
		return true;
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

//! Greyed-out hint at a locker that offers this player nothing because of its settings: "Locker of another faction"
//! or "Only for other roles". It never names the faction or the roles, so it gives nothing away in
//! faction against faction scenarios. Never performable.
class QM_LockerInfoAction : ScriptedUserAction
{
	protected static const int NONE = 0;
	protected static const int OTHER_FACTION = 1;
	protected static const int OTHER_ROLES = 2;

	//------------------------------------------------------------------------------------------------
	protected int GetReason(IEntity user)
	{
		IEntity locker = GetOwner();
		string state = QM_LockerComponent.GetStateKey(locker);
		if (state.IsEmpty() || !user)
			return NONE;

		string factionKey;
		array<string> roles = {};
		QM_LockerComponent.ParseKey(state, factionKey, roles);
		if (!factionKey.IsEmpty() && factionKey != QM_LockerService.GetFactionKey(user))
			return OTHER_FACTION;

		if (roles.IsEmpty())
			return NONE;

		// Roles: only when the player gets nothing here (with locker.showLoadouts "all" other roles may take)
		if (QM_Authority.IsAuthority())
		{
			array<QM_Loadout> offer = {};
			if (QM_LockerService.GetOffer(user, offer, locker) > 0 || QM_LockerService.ServesPlayer(user, locker))
				return NONE;

			return OTHER_ROLES;
		}

		QM_ClientState.EnsureOffer(locker);
		if (!QM_ClientState.IsOfferKnown(locker) || QM_ClientState.GetOfferCount(locker) > 0 || QM_ClientState.CanCapture(locker))
			return NONE;

		return OTHER_ROLES;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return GetReason(user) != NONE;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (GetReason(SCR_PlayerController.GetLocalControlledEntity()) == OTHER_FACTION)
			outName = QM_Text.Get("QM_Locker_OtherFaction");
		else
			outName = QM_Text.Get("QM_Locker_OtherRoles");

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}
