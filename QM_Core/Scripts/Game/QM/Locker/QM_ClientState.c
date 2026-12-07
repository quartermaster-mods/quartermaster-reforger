//! What the local player knows about lockers: the offered loadout names, the cooldown and the capture right.
//! Filled by owner messages from the server; the client never sees loadouts.json.
class QM_ClientState
{
	//! Ask again after this long, in milliseconds (faction or file may have changed)
	protected static const float REFRESH_MS = 30000;

	//! Do not ask more often than this while no answer has come, in milliseconds
	protected static const float RETRY_MS = 5000;

	protected static ref array<string> s_aNames;
	protected static float s_fReceivedAt = -1;
	protected static float s_fRequestedAt = -1;
	protected static float s_fCooldownUntil;
	protected static bool s_bCanCapture;
	protected static string s_sRoleName;
	protected static string s_sEditName;
	protected static string s_sEditId;

	//------------------------------------------------------------------------------------------------
	protected static float Now()
	{
		World world = GetGame().GetWorld();
		if (!world)
			return 0;

		return world.GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	//! Asks the server for a fresh offer when none is known or the known one is old. Cheap to call every frame.
	static void EnsureOffer()
	{
		float now = Now();
		bool stale = s_fReceivedAt < 0 || now - s_fReceivedAt > REFRESH_MS;
		if (!stale)
			return;

		if (s_fRequestedAt >= 0 && now - s_fRequestedAt < RETRY_MS)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!controller)
			return;

		s_fRequestedAt = now;
		controller.QM_RequestOffer();
	}

	//------------------------------------------------------------------------------------------------
	//! Forces a new request on the next EnsureOffer (after a capture or a respawn)
	static void Invalidate()
	{
		s_fReceivedAt = -1;
		s_fRequestedAt = -1;
	}

	//------------------------------------------------------------------------------------------------
	static void SetOffer(string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId)
	{
		s_sEditName = editName;
		s_sEditId = editId;
		if (!s_aNames)
			s_aNames = {};

		s_aNames.Clear();
		if (!names.IsEmpty())
			names.Split("\n", s_aNames, false);

		s_fReceivedAt = Now();
		s_fCooldownUntil = s_fReceivedAt + cooldownLeftSec * 1000;
		s_bCanCapture = canCapture;
		s_sRoleName = roleName;
	}

	//------------------------------------------------------------------------------------------------
	//! Name of the local player's QM role as sent by the server (a string table key or plain text); empty: none
	static string GetRoleName()
	{
		return s_sRoleName;
	}

	//------------------------------------------------------------------------------------------------
	//! The loadout the local admin last took or captured, which "Overwrite loadout" and "Delete loadout" act on;
	//! empty ID: none
	static string GetEditName()
	{
		return s_sEditName;
	}

	//------------------------------------------------------------------------------------------------
	static string GetEditId()
	{
		return s_sEditId;
	}

	//------------------------------------------------------------------------------------------------
	static int GetOfferCount()
	{
		if (!s_aNames)
			return 0;

		return s_aNames.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Entry of the offer: "name", or "name|id" for players who may capture
	static string GetOfferName(int slot)
	{
		string name;
		string id;
		GetOfferEntry(slot, name, id);
		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the loadout ID of the slot, sent only to players who may capture; empty otherwise
	static string GetOfferId(int slot)
	{
		string name;
		string id;
		GetOfferEntry(slot, name, id);
		return id;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetOfferEntry(int slot, out string name, out string id)
	{
		if (!s_aNames || slot < 0 || slot >= s_aNames.Count())
			return;

		string entry = s_aNames[slot];
		int bar = entry.LastIndexOf("|");
		if (bar < 0)
		{
			name = entry;
			return;
		}

		name = entry.Substring(0, bar);
		id = entry.Substring(bar + 1, entry.Length() - bar - 1);
	}

	//------------------------------------------------------------------------------------------------
	static int GetCooldownLeftSec()
	{
		float left = s_fCooldownUntil - Now();
		if (left <= 0)
			return 0;

		return Math.Ceil(left / 1000);
	}

	//------------------------------------------------------------------------------------------------
	static bool CanCapture()
	{
		return s_bCanCapture;
	}

	//------------------------------------------------------------------------------------------------
	static void OnNotify(string key, string p1, string p2)
	{
		// Guard and take check messages arrive while a menu is open (inventory, loadout editor mods) and a hint would
		// go unseen there; they are collected and shown together once every menu is closed
		if (key == "QM_Arsenal_Removed" || key == "QM_Arsenal_Blocked")
		{
			QueueItemNotice(key, p1);
			return;
		}

		// The server state changed (new loadout, cooldown started); ask again before the next display
		if (key == "QM_Locker_Applied" || key == "QM_Locker_AppliedRole" || key == "QM_Capture_Saved" || key == "QM_BaseKit_Saved" || key == "QM_Loadout_Overwritten" || key == "QM_Loadout_Deleted" || key == "QM_Locker_Cooldown" || key == "QM_Locker_NotFound")
			Invalidate();

		string text;
		if (key == "QM_Locker_AppliedRole")
			text = QM_Text.Get("QM_Locker_Applied", p1) + "\n" + QM_Text.Get("QM_Locker_RoleNow", p2);
		else
			text = QM_Text.Get(key, p1, p2);

		SCR_HintManagerComponent.ShowCustomHint(text, QM_Text.Get("QM_Locker_Title"), 4);
	}

	//------------------------------------------------------------------------------------------------
	//! Item names per hint line; the rest is counted ("and N more")
	static const int MAX_NOTICE_NAMES = 4;

	protected static ref map<string, ref array<string>> s_mItemNotices;

	//------------------------------------------------------------------------------------------------
	protected static void QueueItemNotice(string key, string itemName)
	{
		if (!s_mItemNotices)
			s_mItemNotices = new map<string, ref array<string>>();

		array<string> names = s_mItemNotices.Get(key);
		if (!names)
		{
			names = {};
			s_mItemNotices.Set(key, names);
		}

		// Item names are often string table keys; translate them here, the list is joined into one parameter
		if (!itemName.IsEmpty() && itemName.Get(0) == "#")
			itemName = WidgetManager.Translate(itemName);

		if (!names.Contains(itemName))
			names.Insert(itemName);

		GetGame().GetCallqueue().Remove(ShowItemNotices);
		GetGame().GetCallqueue().CallLater(ShowItemNotices, 300, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Waits until no menu is open (SCR_PlayerController.c:636 uses IsAnyMenuOpen the same way), then shows one hint
	protected static void ShowItemNotices()
	{
		if (!s_mItemNotices || s_mItemNotices.IsEmpty())
			return;

		if (GetGame().GetMenuManager().IsAnyMenuOpen())
		{
			GetGame().GetCallqueue().CallLater(ShowItemNotices, 500, false);
			return;
		}

		string text;
		foreach (string key, array<string> names : s_mItemNotices)
		{
			if (!text.IsEmpty())
				text += "\n";

			// A hint has room for a few lines; long lists end in "and N more"
			string joined;
			int shown = Math.Min(names.Count(), MAX_NOTICE_NAMES);
			for (int i = 0; i < shown; i++)
			{
				if (!joined.IsEmpty())
					joined += ", ";

				joined += names[i];
			}

			if (names.Count() > shown)
				joined = QM_Text.Get("QM_Notice_More", joined, (names.Count() - shown).ToString());

			text += QM_Text.Get(key, joined);
		}

		s_mItemNotices.Clear();
		SCR_HintManagerComponent.ShowCustomHint(text, QM_Text.Get("QM_Locker_Title"), 8);
	}
}
