//! One offer as the server sent it, for lockers with one state key
class QM_ClientOffer
{
	ref array<string> m_aNames = {};
	float m_fReceivedAt = -1;
	float m_fRequestedAt = -1;
	bool m_bCanCapture;
	string m_sRoleName;
	string m_sEditName;
	string m_sEditId;
}

//! What the local player knows about lockers: the offered loadout names, the cooldown and the capture right.
//! Filled by owner messages from the server; the client never sees loadouts.json.
//! Offers are kept per locker state key (QM_LockerComponent): "" for unrestricted lockers, one entry per
//! combination of faction and roles otherwise, so lockers with the same settings share one offer.
class QM_ClientState
{
	//! Ask again after this long, in milliseconds (faction or file may have changed)
	protected static const float REFRESH_MS = 30000;

	//! Do not ask more often than this while no answer has come, in milliseconds
	protected static const float RETRY_MS = 5000;

	protected static ref map<string, ref QM_ClientOffer> s_mOffers;
	protected static float s_fCooldownUntil;
	//! locker.menu from quartermaster.json, sent with every offer
	protected static bool s_bMenu;
	//! locker.faceChoice, sent with every offer
	protected static bool s_bFaceChoice;

	//------------------------------------------------------------------------------------------------
	protected static float Now()
	{
		World world = GetGame().GetWorld();
		if (!world)
			return 0;

		return world.GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	protected static QM_ClientOffer GetEntry(string key, bool create)
	{
		if (!s_mOffers)
		{
			if (!create)
				return null;

			s_mOffers = new map<string, ref QM_ClientOffer>();
		}

		QM_ClientOffer entry = s_mOffers.Get(key);
		if (!entry && create)
		{
			entry = new QM_ClientOffer();
			s_mOffers.Set(key, entry);
		}

		return entry;
	}

	//------------------------------------------------------------------------------------------------
	//! Asks the server for a fresh offer of this locker (null: an unrestricted one) when none is known or the known
	//! one is old. Cheap to call every frame.
	static void EnsureOffer(IEntity locker = null)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), true);
		float now = Now();
		bool stale = entry.m_fReceivedAt < 0 || now - entry.m_fReceivedAt > REFRESH_MS;
		if (!stale)
			return;

		if (entry.m_fRequestedAt >= 0 && now - entry.m_fRequestedAt < RETRY_MS)
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!controller)
			return;

		entry.m_fRequestedAt = now;
		controller.QM_RequestOffer(locker);
	}

	//------------------------------------------------------------------------------------------------
	//! Forces a new request on the next EnsureOffer (after a capture or a respawn)
	static void Invalidate()
	{
		if (s_mOffers)
			s_mOffers.Clear();
	}

	//------------------------------------------------------------------------------------------------
	static void SetOffer(string lockerKey, string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId, bool menu, bool faceChoice)
	{
		s_bMenu = menu;
		s_bFaceChoice = faceChoice;

		// The unrestricted offer also arrives as a push when loadouts or locker settings changed: the offers of
		// restricted lockers may be outdated as well
		if (lockerKey.IsEmpty())
			Invalidate();

		QM_ClientOffer entry = GetEntry(lockerKey, true);
		entry.m_aNames.Clear();
		if (!names.IsEmpty())
			names.Split("\n", entry.m_aNames, false);

		entry.m_fReceivedAt = Now();
		entry.m_fRequestedAt = -1;

		// Capture right and edit target depend on the locker (QM_LockerService.ServesPlayer)
		entry.m_bCanCapture = canCapture;
		entry.m_sRoleName = roleName;
		entry.m_sEditName = editName;
		entry.m_sEditId = editId;
		s_fCooldownUntil = entry.m_fReceivedAt + cooldownLeftSec * 1000;
	}

	//------------------------------------------------------------------------------------------------
	//! Name of the local player's QM role as sent by the server (a string table key or plain text); empty: none
	static string GetRoleName(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry)
			return string.Empty;

		return entry.m_sRoleName;
	}

	//------------------------------------------------------------------------------------------------
	//! The loadout the local admin last took or captured, which "Overwrite loadout" and "Delete loadout" act on;
	//! empty ID: none
	static string GetEditName(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry)
			return string.Empty;

		return entry.m_sEditName;
	}

	//------------------------------------------------------------------------------------------------
	static string GetEditId(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry)
			return string.Empty;

		return entry.m_sEditId;
	}

	//------------------------------------------------------------------------------------------------
	//! true once the server answered for this locker's settings
	static bool IsOfferKnown(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		return entry && entry.m_fReceivedAt >= 0;
	}

	//------------------------------------------------------------------------------------------------
	static int GetOfferCount(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry)
			return 0;

		return entry.m_aNames.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Entry of the offer: "name", or "name|id" for players who may capture
	static string GetOfferName(IEntity locker, int slot)
	{
		string name;
		string id;
		GetOfferEntry(locker, slot, name, id);
		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the loadout ID of the slot, sent only to players who may capture; empty otherwise
	static string GetOfferId(IEntity locker, int slot)
	{
		string name;
		string id;
		GetOfferEntry(locker, slot, name, id);
		return id;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetOfferEntry(IEntity locker, int slot, out string name, out string id)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry || slot < 0 || slot >= entry.m_aNames.Count())
			return;

		string line = entry.m_aNames[slot];
		int bar = line.LastIndexOf("|");
		if (bar < 0)
		{
			name = line;
			return;
		}

		name = line.Substring(0, bar);
		id = QM_Str.Tail(line, bar + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! Does the server offer the locker menu (locker.menu)?
	static bool IsMenuOn()
	{
		return s_bMenu;
	}

	//------------------------------------------------------------------------------------------------
	//! Does the server offer the face choice in the locker menu (locker.faceChoice)?
	static bool IsFaceChoiceOn()
	{
		return s_bFaceChoice;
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
	static bool CanCapture(IEntity locker)
	{
		QM_ClientOffer entry = GetEntry(QM_LockerComponent.GetStateKey(locker), false);
		if (!entry)
			return false;

		return entry.m_bCanCapture;
	}

	//------------------------------------------------------------------------------------------------
	static void OnNotify(string key, string p1, string p2)
	{
		// Guard and take check messages arrive while a menu is open (inventory, loadout editor mods) and a hint would
		// go unseen there; they are collected and shown together once every menu is closed
		if (key == "QM_Repair_Preview")
		{
			QM_RepairDialog.OnPreview(p1, p2);
			return;
		}

		if (key == "QM_Arsenal_Removed" || key == "QM_Arsenal_Blocked")
		{
			QueueItemNotice(key, p1);
			return;
		}

		// The server state changed (new loadout, cooldown started); ask again before the next display
		if (key == "QM_Locker_Applied" || key == "QM_Locker_AppliedRole" || key == "QM_Locker_AppliedSkipped" || key == "QM_Capture_Saved" || key == "QM_BaseKit_Saved" || key == "QM_Loadout_Overwritten" || key == "QM_Loadout_Deleted" || key == "QM_Locker_Cooldown" || key == "QM_Locker_NotFound")
			Invalidate();

		string text;
		if (key == "QM_Locker_AppliedRole" || key == "QM_Locker_AppliedSkipped")
		{
			// p2: "<role>|<count>|<names>" (QM_LockerService.SkippedNotice), role and skipped part each optional
			array<string> parts = {};
			p2.Split("|", parts, false);
			text = QM_Text.Get("QM_Locker_Applied", p1);
			if (key == "QM_Locker_AppliedRole" && !parts.IsEmpty())
				text += "\n" + QM_Text.Get("QM_Locker_RoleNow", parts[0]);
			if (parts.Count() >= 3)
				text += "\n" + QM_Text.Get("QM_Locker_Skipped", parts[1], parts[2]);
		}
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
