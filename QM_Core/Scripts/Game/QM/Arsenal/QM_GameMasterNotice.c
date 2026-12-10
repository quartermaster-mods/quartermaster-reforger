//! Owner: a yellow popup when the local player becomes Game Master or stops being one while crates hide items by
//! role (arsenal.guard=remove), so an admin testing a role knows what the crates show. The crate title carries the
//! short notice as well (QM_ArsenalFilter.Label); the popup cannot show inside the inventory, because vanilla hides
//! popups while it is open (SCR_PopupNotification.c, EOnFrame, m_bInventoryOpen).
class QM_GameMasterNotice
{
	protected static SCR_EditorManagerEntity s_Editor;
	protected static bool s_bPending;
	protected static bool s_bPendingGameMaster;

	//------------------------------------------------------------------------------------------------
	//! Listens to the local editor manager (SCR_EditorManagerEntity.c:841); its limited state flips when the
	//! player gets or loses an unlimited editor mode (UpdateLimited, :579, invokes GetOnLimitedChange, :745)
	static void Watch()
	{
		SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
		if (!editor || editor == s_Editor)
			return;

		if (s_Editor)
		{
			s_Editor.GetOnLimitedChange().Remove(OnLimitedChange);
			s_Editor.GetOnClosed().Remove(OnEditorClosed);
		}

		s_Editor = editor;
		editor.GetOnLimitedChange().Insert(OnLimitedChange);
		editor.GetOnClosed().Insert(OnEditorClosed);
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnLimitedChange(bool limited)
	{
		// The Game Master sees every locker loadout: ask for the new offer whatever the guard mode
		QM_ClientState.Invalidate();

		if (!QM_ClientRules.IsGuardRemoving() || !QM_ClientRules.GmSeesAll())
			return;

		s_bPending = true;
		s_bPendingGameMaster = !limited;

		// The popup layer is hidden while the editor is open outside building mode (SCR_PopupNotification.c,
		// OnEditorOpened); it shows once the player is back in the world
		if (s_Editor && s_Editor.IsOpened())
			return;

		Show();
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnEditorClosed()
	{
		if (s_bPending)
			Show();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Show()
	{
		s_bPending = false;
		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (!popup)
			return;

		string key = "QM_Arsenal_GameMasterOff";
		if (s_bPendingGameMaster)
			key = "QM_Arsenal_GameMasterOn";

		// SCR_PopupNotification.c:282
		popup.PopupMsg(QM_Text.Get(key), 6);
	}
}
