//! The item rules of the local player on the owner (design: Arsenal whitelist, hiding). The server sends the player's
//! profile with every spawn (QM_SpawnService.Publish -> SCR_PlayerController.QM_SetItemRules_S); the owner then
//! evaluates every prefab of its item database once (QM_RuleEngine.Evaluate) and keeps the result, so an arsenal
//! crate only looks prefabs up when it opens. The server still decides every take (take check, inventory guard).
class QM_ClientRules
{
	protected static ref QM_ClientRules s_Local;

	protected ref QM_RuleProfile m_Profile;
	protected ref QM_RuleContext m_Context = new QM_RuleContext();
	protected string m_sFactionKey;
	protected string m_sGuard = QM_Config.GUARD_REMOVE;
	//! arsenal.gmSeesAll: a Game Master sees and takes everything (off: the role's rules as for every player)
	protected bool m_bGmSeesAll;
	protected ref set<ResourceName> m_Allowed = new set<ResourceName>();
	protected ref set<ResourceName> m_Denied = new set<ResourceName>();

	//------------------------------------------------------------------------------------------------
	//! Server: "guard;unclassifiedAllow;medicalKitsAllow;ifak GUIDs (comma-separated);blockEnemyWeapons;
	//! blockEnemyClothing;faction;GUIDs off for everyone (comma-separated, only without a profile)~profile" (profile
	//! text of QM_RuleProfile.Encode, empty without a profile)
	static string EncodeFor(int playerId)
	{
		string factionKey;
		SCR_Faction faction = QM_RuleEngine.FactionOf(GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
		if (faction)
			factionKey = faction.GetFactionKey();

		QM_RuleContext context = QM_RuleStore.Get().GetContext();
		int unclassifiedAllow;
		if (context.m_bUnclassifiedAllow)
			unclassifiedAllow = 1;

		int medicalKitsAllow;
		if (context.m_bMedicalKitsAllow)
			medicalKitsAllow = 1;

		string ifak;
		foreach (int i, string guid : context.m_Ifak)
		{
			if (i > 0)
				ifak += ",";

			ifak += guid;
		}

		int enemyWeapons;
		if (context.m_bBlockEnemyWeapons)
			enemyWeapons = 1;

		int enemyClothing;
		if (context.m_bBlockEnemyClothing)
			enemyClothing = 1;

		string profileText;
		string noProfileDeny;
		QM_RuleProfile profile = QM_RuleEngine.ProfileOf(playerId, factionKey);
		if (profile)
		{
			profileText = profile.Encode();
		}
		else
		{
			foreach (int n, string deniedGuid : context.m_NoProfileDeny)
			{
				if (n > 0)
					noProfileDeny += ",";

				noProfileDeny += deniedGuid;
			}
		}

		// Header field 8: arsenal.gmSeesAll (1.9.1); string.Format takes nine values, so it is appended
		string gmSeesAll = "0";
		if (QM_Config.Get().m_bArsenalGmSeesAll)
			gmSeesAll = "1";

		string header = string.Format("%1;%2;%3;%4;%5;%6;%7;%8", QM_Config.Get().m_sArsenalGuard, unclassifiedAllow, medicalKitsAllow, ifak, enemyWeapons, enemyClothing, factionKey, noProfileDeny);
		return header + ";" + gmSeesAll + "~" + profileText;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: new rules arrived; evaluates the whole item database once
	static void OnReceived(string encoded)
	{
		int split = encoded.IndexOf("~");
		if (split < 0)
		{
			s_Local = null;
			return;
		}

		array<string> header = {};
		encoded.Substring(0, split).Split(";", header, false);
		if (header.Count() < 7)
		{
			s_Local = null;
			return;
		}

		QM_ClientRules rules = new QM_ClientRules();
		rules.m_sGuard = header[0];
		rules.m_Context.m_bUnclassifiedAllow = header[1].ToInt() == 1;
		rules.m_Context.m_bMedicalKitsAllow = header[2].ToInt() == 1;
		array<string> ifak = {};
		header[3].Split(",", ifak, true);
		foreach (string guid : ifak)
			rules.m_Context.m_Ifak.Insert(guid);

		rules.m_Context.m_bBlockEnemyWeapons = header[4].ToInt() == 1;
		rules.m_Context.m_bBlockEnemyClothing = header[5].ToInt() == 1;
		rules.m_sFactionKey = header[6];
		if (header.Count() > 7)
		{
			array<string> denied = {};
			header[7].Split(",", denied, true);
			foreach (string offGuid : denied)
				rules.m_Context.m_NoProfileDeny.Insert(offGuid);
		}

		rules.m_bGmSeesAll = header.Count() > 8 && header[8] == "1";
		rules.m_Profile = QM_RuleProfile.Decode(encoded.Substring(split + 1, encoded.Length() - split - 1));
		rules.Build();
		s_Local = rules;
		QM_GameMasterNotice.Watch();
	}

	//------------------------------------------------------------------------------------------------
	protected void Build()
	{
		int start = System.GetTickCount();
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		foreach (QM_ItemInfo item : items)
			Classify(item.m_sPrefab);

		string profileId = "none";
		if (m_Profile)
			profileId = m_Profile.m_sId;

		QM_Log.Info("Arsenal", "QM_Arsenal_RulesReady", string.Format("profile %1, arsenal.guard=%2: %3 of %4 items allowed, evaluated in %5 ms",
			profileId, m_sGuard, m_Allowed.Count(), items.Count(), System.GetTickCount() - start));
	}

	//------------------------------------------------------------------------------------------------
	protected bool Classify(ResourceName prefab)
	{
		string reason;
		if (QM_RuleEngine.Evaluate(m_Profile, m_Context, prefab, reason, m_sFactionKey))
		{
			m_Allowed.Insert(prefab);
			return true;
		}

		m_Denied.Insert(prefab);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: should arsenal crates hide what the role may not take? Only with arsenal.guard=remove, never for the GM.
	static bool IsHiding()
	{
		if (!s_Local || s_Local.m_sGuard != QM_Config.GUARD_REMOVE)
			return false;

		// The local editor manager (SCR_EditorManagerEntity.c:841); unlimited means Game Master (:539). Game Masters
		// see everything only with arsenal.gmSeesAll (Ben, 10 December 2026: the crate title alone misled)
		if (!s_Local.m_bGmSeesAll)
			return true;

		SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
		return !editor || editor.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: do the rules hide items in crates (arsenal.guard=remove), Game Master aside?
	static bool IsGuardRemoving()
	{
		return s_Local && s_Local.m_sGuard == QM_Config.GUARD_REMOVE;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: arsenal.gmSeesAll: a Game Master is left out of the item rules
	static bool GmSeesAll()
	{
		return s_Local && s_Local.m_bGmSeesAll;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: would crates hide items, but the local player is Game Master and sees everything? Crates say so in
	//! their title, so an admin testing a role is not misled.
	static bool IsGameMasterExempt()
	{
		if (!IsGuardRemoving() || !s_Local.m_bGmSeesAll)
			return false;

		SCR_EditorManagerEntity editor = SCR_EditorManagerEntity.GetInstance();
		return editor && !editor.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: may the local player take the prefab? Prefabs the item database did not know are evaluated once.
	static bool IsAllowed(ResourceName prefab)
	{
		if (!s_Local || prefab.IsEmpty())
			return true;

		if (s_Local.m_Allowed.Contains(prefab))
			return true;

		if (s_Local.m_Denied.Contains(prefab))
			return false;

		return s_Local.Classify(prefab);
	}
}
