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
	//! Wells of the local character's weapons (AllowsCarried), read again after half a second
	protected ref set<string> m_CarriedWells;
	protected int m_iCarriedAt;

	//------------------------------------------------------------------------------------------------
	//! Server: "guard;unclassifiedAllow;medicalKitsAllow;ifak GUIDs (comma-separated);blockEnemyWeapons;
	//! blockEnemyClothing;faction;GUIDs off for everyone (comma-separated, only without a profile);gmSeesAll;GUIDs on
	//! for everyone (comma-separated, only without a profile)~profile" (profile
	//! text of QM_RuleProfile.Encode, empty without a profile)
	static string EncodeFor(int playerId)
	{
		string factionKey;
		SCR_Faction faction = QM_RuleEngine.FactionOf(GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
		if (faction)
			factionKey = faction.GetFactionKey();

		QM_RuleContext context = QM_RuleStore.Get().GetContext();
		// Without a profile the owner gets the no-profile value (QM roles off): one field serves both
		QM_RuleProfile ownProfile = QM_RuleEngine.ProfileOf(playerId, factionKey);
		int unclassifiedAllow;
		if ((ownProfile && context.m_bUnclassifiedAllow) || (!ownProfile && context.m_bNoProfileUnclassifiedAllow))
			unclassifiedAllow = 1;

		int medicalKitsAllow;
		if (context.m_bMedicalKitsAllow)
			medicalKitsAllow = 1;

		// "*": no list chosen, every medical item
		string ifak;
		if (context.m_bIfakAll)
			ifak = "*";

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
		string noProfileAllow;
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

			foreach (int m, string allowedGuid : context.m_NoProfileAllow)
			{
				if (m > 0)
					noProfileAllow += ",";

				noProfileAllow += allowedGuid;
			}
		}

		// Header field 8: arsenal.gmSeesAll (1.9.1); string.Format takes nine values, so it is appended
		string gmSeesAll = "0";
		if (QM_Config.Get().m_bArsenalGmSeesAll)
			gmSeesAll = "1";

		// No string.Format: it cuts its result at about 8000 characters, and the GUID lists can be longer
		string header = QM_Config.Get().m_sArsenalGuard + ";" + unclassifiedAllow.ToString() + ";" + medicalKitsAllow.ToString() + ";" + ifak + ";" + enemyWeapons.ToString() + ";" + enemyClothing.ToString() + ";" + factionKey + ";" + noProfileDeny;
		// Header field 9: GUIDs on for everyone (stage 2), only without a profile, appended like field 8
		// Header fields 10 and 11: arsenal.ammo and the wells of the faction's weapons (arsenal.ammo "faction"), class
		// names joined with ","; empty for other modes
		string factionWells;
		if (context.m_sAmmoMode == QM_Config.AMMO_FACTION && ownProfile)
		{
			set<string> wells = context.FactionWells(factionKey);
			if (wells)
			{
				foreach (int w, string well : wells)
				{
					if (w > 0)
						factionWells += ",";

					factionWells += well;
				}
			}
		}

		string encoded = header + ";" + gmSeesAll + ";" + noProfileAllow + ";" + context.m_sAmmoMode + ";" + factionWells + "~" + profileText;

		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! Diagnosis: how many items of the item database the profile allows, and the most frequent reasons for the rest
	static string Survey(QM_RuleProfile profile, notnull QM_RuleContext context, string factionKey)
	{
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		map<string, int> reasons = new map<string, int>();
		int allowed;
		foreach (QM_ItemInfo item : items)
		{
			string reason;
			if (QM_RuleEngine.Evaluate(profile, context, item.m_sPrefab, reason, factionKey))
			{
				allowed++;
				continue;
			}

			reasons.Set(reason, reasons.Get(reason) + 1);
		}

		string text = string.Format("%1 of %2 allowed;", allowed, items.Count());
		foreach (string why, int count : reasons)
			text += string.Format(" %1x %2;", count, why);

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: new rules arrived; evaluates the whole item database once
	static void OnReceived(string encoded)
	{
		// Split, not Substring: Substring returned at most about 8000 characters, the profile lost its groups and
		// every item was hidden (group server, 10 December 2026, from 547 GUIDs switched off in the arsenal browser)
		array<string> halves = {};
		encoded.Split("~", halves, false);
		if (halves.Count() != 2)
		{
			s_Local = null;
			return;
		}

		array<string> header = {};
		halves[0].Split(";", header, false);
		if (header.Count() < 7)
		{
			s_Local = null;
			return;
		}

		QM_ClientRules rules = new QM_ClientRules();
		rules.m_sGuard = header[0];
		rules.m_Context.m_bUnclassifiedAllow = header[1].ToInt() == 1;
		rules.m_Context.m_bNoProfileUnclassifiedAllow = rules.m_Context.m_bUnclassifiedAllow;
		rules.m_Context.m_bMedicalKitsAllow = header[2].ToInt() == 1;
		array<string> ifak = {};
		rules.m_Context.m_bIfakAll = header[3] == "*";
		header[3].Split(",", ifak, true);
		foreach (string guid : ifak)
		{
			if (guid != "*")
				rules.m_Context.m_Ifak.Insert(guid);
		}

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
		if (header.Count() > 9)
		{
			array<string> allowed = {};
			header[9].Split(",", allowed, true);
			foreach (string onGuid : allowed)
				rules.m_Context.m_NoProfileAllow.Insert(onGuid);
		}

		// Fields 10 and 11 (arsenal.ammo); an older server sends neither: its rule, ammo of the own role
		if (header.Count() > 10)
		{
			rules.m_Context.m_sAmmoMode = header[10];
			array<string> wells = {};
			if (header.Count() > 11)
				header[11].Split(",", wells, true);

			set<string> factionWells = new set<string>();
			foreach (string well : wells)
				factionWells.Insert(well);

			rules.m_Context.m_FactionWells.Set(rules.m_sFactionKey, factionWells);
		}

		rules.m_Profile = QM_RuleProfile.Decode(halves[1]);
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

		// Diagnosis (hotfix 10 December 2026): the reasons on the owner, to compare with the server's QM_Rules_Survey
		int denyCount = -1;
		int groupCount = -1;
		if (m_Profile)
		{
			denyCount = m_Profile.m_Deny.Count();
			groupCount = m_Profile.m_aGroups.Count();
		}

		QM_Log.Info("Arsenal", "QM_Rules_Survey", string.Format("owner, faction '%1', deny %2, groups %3, unclassifiedAllow %4: %5", m_sFactionKey, denyCount, groupCount, m_Context.m_bUnclassifiedAllow, Survey(m_Profile, m_Context, m_sFactionKey)));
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

		if (!s_Local.m_Denied.Contains(prefab) && s_Local.Classify(prefab))
			return true;

		return s_Local.AllowsCarried(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! arsenal.ammo "carried"/"faction": ammo for a weapon the local character carries; not cached, the weapons change.
	//! The wells are read at most every half second, a crate asks for many items at once.
	protected bool AllowsCarried(ResourceName prefab)
	{
		if (m_Context.m_sAmmoMode != QM_Config.AMMO_CARRIED && m_Context.m_sAmmoMode != QM_Config.AMMO_FACTION)
			return false;

		IEntity character = SCR_PlayerController.GetLocalControlledEntity();
		if (!character)
			return false;

		int now = System.GetTickCount();
		if (!m_CarriedWells || now - m_iCarriedAt > 500)
		{
			m_CarriedWells = QM_RuleEngine.CarriedWells(character);
			m_iCarriedAt = now;
		}

		return QM_RuleEngine.AllowsForCarried(m_Profile, m_Context, prefab, m_sFactionKey, character, m_CarriedWells);
	}
}
