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
	static void SetOffer(string names, int cooldownLeftSec, bool canCapture, string roleName)
	{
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
	static int GetOfferCount()
	{
		if (!s_aNames)
			return 0;

		return s_aNames.Count();
	}

	//------------------------------------------------------------------------------------------------
	static string GetOfferName(int slot)
	{
		if (!s_aNames || slot < 0 || slot >= s_aNames.Count())
			return string.Empty;

		return s_aNames[slot];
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
		// The server state changed (new loadout, cooldown started); ask again before the next display
		if (key == "QM_Locker_Applied" || key == "QM_Capture_Saved" || key == "QM_BaseKit_Saved" || key == "QM_Locker_Cooldown" || key == "QM_Locker_NotFound")
			Invalidate();

		SCR_HintManagerComponent.ShowCustomHint(QM_Text.Get(key, p1, p2), QM_Text.Get("QM_Locker_Title"), 4);
	}
}
