//! Spawn rules (design: Roles, spawn and restart). One evaluation for server and client: the server builds the
//! rules from quartermaster.json and its record of who has spawned; the client uses the copy its player controller got.
//!
//! - Fixed spawn points are named by their entity name. Before a player's first spawn since the server start the
//!   join list applies (empty: the respawn list), afterwards the respawn list; an empty list allows every point.
//!   A list only restricts factions that have at least one listed point, so no faction is left without a spawn.
//!   Clients know the entity names of world-placed points (they load the same world file); tested on the
//!   dedicated dev server on 3 December 2026.
//! - Radio backpack spawns (SCR_PlayerRadioSpawnPoint) follow spawn.radioBackpack: off, group or faction.
//! - Other points that move with players or were set up in the mission (player spawn points, deployed radios,
//!   radio vehicles) keep their vanilla rules.
class QM_SpawnRules
{
	static const int RADIO_OFF = 0;
	static const int RADIO_GROUP = 1;
	static const int RADIO_FACTION = 2;

	int m_iRadioBackpack = RADIO_GROUP;
	bool m_bHasSpawned;
	ref array<string> m_aRespawnPoints = {};
	ref array<string> m_aJoinPoints = {};

	protected static ref ScriptInvokerVoid s_OnClientRulesChanged;

	//------------------------------------------------------------------------------------------------
	//! \return true if the player may see and use the spawn point. Server: rules from QM_SpawnService.
	//! Client: the rules of the local player; other players' points are left to the server.
	static bool IsAllowed(notnull SCR_SpawnPoint spawnPoint, int playerId)
	{
		QM_SpawnRules rules;
		if (QM_Authority.IsAuthority())
			rules = QM_SpawnService.RulesFor(playerId);
		else if (playerId == SCR_PlayerController.GetLocalPlayerId())
			rules = QM_SpawnRules.GetLocal();

		if (!rules)
			return true;

		return rules.Allows(spawnPoint, playerId);
	}

	//------------------------------------------------------------------------------------------------
	bool Allows(notnull SCR_SpawnPoint spawnPoint, int playerId)
	{
		SCR_PlayerRadioSpawnPoint radio = SCR_PlayerRadioSpawnPoint.Cast(spawnPoint);
		if (radio)
			return AllowsRadio(radio, playerId);

		if (SCR_PlayerSpawnPoint.Cast(spawnPoint) || SCR_DeployableSpawnPoint.Cast(spawnPoint) || SCR_RadioVehicleSpawnPoint.Cast(spawnPoint))
			return true;

		array<string> names = m_aRespawnPoints;
		if (!m_bHasSpawned && !m_aJoinPoints.IsEmpty())
			names = m_aJoinPoints;

		if (names.IsEmpty() || Matches(spawnPoint.GetName(), names))
			return true;

		return !FactionHasListedPoint(spawnPoint.GetFactionKey(), names);
	}

	//------------------------------------------------------------------------------------------------
	//! Group: only radio backpacks carried by a member of the player's own group; no group, no radio spawn
	protected bool AllowsRadio(notnull SCR_PlayerRadioSpawnPoint radio, int playerId)
	{
		if (m_iRadioBackpack == RADIO_FACTION)
			return true;

		if (m_iRadioBackpack == RADIO_OFF)
			return false;

		SCR_GroupsManagerComponent groups = SCR_GroupsManagerComponent.GetInstance();
		if (!groups)
			return true;

		SCR_AIGroup own = groups.GetPlayerGroup(playerId);
		return own && own == groups.GetPlayerGroup(radio.GetPlayerID());
	}

	//------------------------------------------------------------------------------------------------
	//! An entry matches the entity name exactly, or as a prefix when it ends with * (QM_Spawn_North_*)
	static bool Matches(string entityName, notnull array<string> names)
	{
		if (entityName.IsEmpty())
			return false;

		foreach (string entry : names)
		{
			if (entry.EndsWith("*"))
			{
				if (entityName.StartsWith(entry.Substring(0, entry.Length() - 1)))
					return true;
			}
			else if (entityName == entry)
			{
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FactionHasListedPoint(string factionKey, notnull array<string> names)
	{
		foreach (SCR_SpawnPoint spawnPoint : SCR_SpawnPoint.GetSpawnPoints())
		{
			if (spawnPoint && spawnPoint.GetFactionKey() == factionKey && Matches(spawnPoint.GetName(), names))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One line each: radio backpack mode, has spawned (0/1), respawn names, join names (comma-separated)
	string Encode()
	{
		int spawned;
		if (m_bHasSpawned)
			spawned = 1;

		return string.Format("%1\n%2\n%3\n%4", m_iRadioBackpack, spawned, QM_Str.Join(m_aRespawnPoints, ","), QM_Str.Join(m_aJoinPoints, ","));
	}

	//------------------------------------------------------------------------------------------------
	static QM_SpawnRules Decode(string text)
	{
		array<string> lines = {};
		text.Split("\n", lines, false);
		if (lines.Count() < 4)
			return null;

		QM_SpawnRules rules = new QM_SpawnRules();
		rules.m_iRadioBackpack = lines[0].ToInt();
		rules.m_bHasSpawned = lines[1].ToInt() == 1;
		lines[2].Split(",", rules.m_aRespawnPoints, true);
		lines[3].Split(",", rules.m_aJoinPoints, true);
		return rules;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the rules the local player controller received, or null before they arrived
	static QM_SpawnRules GetLocal()
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!controller)
			return null;

		return controller.QM_GetSpawnRules();
	}

	//------------------------------------------------------------------------------------------------
	//! Raised on the owner when new rules arrive, so an open deploy menu can update its spawn point list
	static ScriptInvokerVoid GetOnClientRulesChanged()
	{
		if (!s_OnClientRulesChanged)
			s_OnClientRulesChanged = new ScriptInvokerVoid();

		return s_OnClientRulesChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! "off", "group" or "faction" (spawn.radioBackpack) as RADIO_*; anything else is group
	static int RadioModeOf(string name)
	{
		if (name == "off")
			return RADIO_OFF;

		if (name == "faction")
			return RADIO_FACTION;

		return RADIO_GROUP;
	}

	//------------------------------------------------------------------------------------------------
	static string RadioModeName(int mode)
	{
		if (mode == RADIO_OFF)
			return "off";

		if (mode == RADIO_FACTION)
			return "faction";

		return "group";
	}
}
