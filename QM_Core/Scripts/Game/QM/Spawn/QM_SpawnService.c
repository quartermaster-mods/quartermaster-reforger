//! Server side of the spawn rules (design: Roles, spawn and restart). Keeps who has spawned since the server
//! start, builds each player's rules and replicates them to the player's controller, which the deploy menu reads.
class QM_SpawnService
{
	//! Lock keys (QM_RoleService.LockKey) of players who have spawned since the server start
	protected static ref array<string> s_aSpawned;

	//! Config and mission header rules without the per-player part, built once
	protected static ref QM_SpawnRules s_Base;

	//------------------------------------------------------------------------------------------------
	//! Server, at game start: reads the rules and logs them
	static void Init()
	{
		QM_SpawnRules base = GetBase();
		if (base.m_aRespawnPoints.IsEmpty() && base.m_aJoinPoints.IsEmpty())
			QM_Log.Info("Spawn", "QM_Spawn_Rules", string.Format("no spawn point lists, every vanilla point is offered; radio backpack spawns: %1", QM_SpawnRules.RadioModeName(base.m_iRadioBackpack)));
		else
			QM_Log.Info("Spawn", "QM_Spawn_Rules", string.Format("respawn points [%1], join points [%2], radio backpack spawns: %3", Describe(base.m_aRespawnPoints, "all"), Describe(base.m_aJoinPoints, "same as respawn"), QM_SpawnRules.RadioModeName(base.m_iRadioBackpack)));

		WarnUnknownNames(base.m_aRespawnPoints, "spawn.respawnPoints");
		WarnUnknownNames(base.m_aJoinPoints, "spawn.joinPoints");
	}

	//------------------------------------------------------------------------------------------------
	//! Server: builds the spawn rules again from a reloaded quartermaster.json
	static void Reload()
	{
		s_Base = null;
		Init();
	}

	//------------------------------------------------------------------------------------------------
	//! The mission header field m_sQM_RespawnPoints overrides spawn.respawnPoints
	protected static QM_SpawnRules GetBase()
	{
		if (s_Base)
			return s_Base;

		QM_Config config = QM_Config.Get();
		s_Base = new QM_SpawnRules();
		s_Base.m_iRadioBackpack = config.m_iSpawnRadioBackpack;
		s_Base.m_aRespawnPoints.Copy(config.m_aSpawnRespawnPoints);
		s_Base.m_aJoinPoints.Copy(config.m_aSpawnJoinPoints);

		SCR_MissionHeader header = SCR_MissionHeader.Cast(GetGame().GetMissionHeader());
		if (header && !header.m_sQM_RespawnPoints.IsEmpty())
		{
			s_Base.m_aRespawnPoints.Clear();
			array<string> names = {};
			header.m_sQM_RespawnPoints.Split(",", names, true);
			foreach (string name : names)
			{
				name.TrimInPlace();
				if (!name.IsEmpty())
					s_Base.m_aRespawnPoints.Insert(name);
			}

			QM_Log.Info("Spawn", "QM_Config_MissionHeader", "m_sQM_RespawnPoints overrides spawn.respawnPoints");
		}

		return s_Base;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the rules for one player: the shared lists plus whether the player has spawned yet
	static QM_SpawnRules RulesFor(int playerId)
	{
		QM_SpawnRules base = GetBase();
		QM_SpawnRules rules = new QM_SpawnRules();
		rules.m_iRadioBackpack = base.m_iRadioBackpack;
		rules.m_aRespawnPoints = base.m_aRespawnPoints;
		rules.m_aJoinPoints = base.m_aJoinPoints;
		rules.m_bHasSpawned = HasSpawned(playerId);
		return rules;
	}

	//------------------------------------------------------------------------------------------------
	static bool HasSpawned(int playerId)
	{
		return s_aSpawned && s_aSpawned.Contains(QM_RoleService.LockKey(playerId));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player spawned; from now on the respawn list applies
	static void OnPlayerSpawned(int playerId)
	{
		if (!s_aSpawned)
			s_aSpawned = {};

		string key = QM_RoleService.LockKey(playerId);
		if (!s_aSpawned.Contains(key))
			s_aSpawned.Insert(key);

		Publish(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: replicates the player's rules to the player's controller (after login, audit and spawn)
	static void Publish(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		controller.QM_SetSpawnRules_S(RulesFor(playerId).Encode());
		// The item rules depend on the role and faction, which change only with a spawn
		controller.QM_SetItemRules_S(QM_ClientRules.EncodeFor(playerId));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called when CanReserveFor_S refuses a point because of the QM rules
	static void LogRefused(notnull SCR_SpawnPoint spawnPoint, int playerId)
	{
		string name = spawnPoint.GetName();
		if (name.IsEmpty())
			name = "(unnamed)";

		QM_Log.Info("Spawn", "QM_Spawn_Refused", string.Format("player %1 may not spawn at %2 (%3, faction %4)", playerId, name, spawnPoint.Type(), spawnPoint.GetFactionKey()));
	}

	//------------------------------------------------------------------------------------------------
	//! A listed name that matches no spawn point in the world is almost always a typo
	protected static void WarnUnknownNames(notnull array<string> names, string option)
	{
		foreach (string entry : names)
		{
			array<string> single = {entry};
			bool found;
			foreach (SCR_SpawnPoint spawnPoint : SCR_SpawnPoint.GetSpawnPoints())
			{
				if (spawnPoint && QM_SpawnRules.Matches(spawnPoint.GetName(), single))
				{
					found = true;
					break;
				}
			}

			if (!found)
				QM_Log.Warn("Spawn", "QM_Config_Invalid", string.Format("%1: no spawn point named '%2' in this world", option, entry));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string Describe(notnull array<string> names, string whenEmpty)
	{
		if (names.IsEmpty())
			return whenEmpty;

		string text;
		foreach (int i, string name : names)
		{
			if (i > 0)
				text += ", ";

			text += name;
		}

		return text;
	}
}
