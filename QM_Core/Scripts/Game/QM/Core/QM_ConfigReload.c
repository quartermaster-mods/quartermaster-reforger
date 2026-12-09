//! Reads the QM files again during the mission (design: Reload the QM files at runtime, planned for 1.9.1).
//! Called by the Game Master action, the settings page and the setup assistant. Each file is loaded into a new
//! store first; a file that does not parse or fails its checks keeps the old state and is named in the log.
//! What follows a reload:
//! - quartermaster.json: values, spawn rules and provider choice (sources.*) apply at once.
//! - roles.json: the role slots are published again; factions already in the table keep their place.
//! - whitelist.json: rules rebuilt and sent to every player; new extra items are added, removed ones stay until
//!   the next restart (QM_ExtraItems.Apply).
//! - loadouts.json: offers pushed to every player, as after a capture.
class QM_ConfigReload
{
	static const string FILE_CONFIG = "quartermaster.json";
	static const string FILE_ROLES = "roles.json";
	static const string FILE_WHITELIST = "whitelist.json";
	static const string FILE_LOADOUTS = "loadouts.json";

	//------------------------------------------------------------------------------------------------
	//! Server: reloads every QM file. \param byPlayerId the Game Master who asked, 0 for the server itself
	//! \param outRefused the files that kept their old state, comma separated
	//! \return true if every file loaded
	static bool ReloadAll_S(int byPlayerId, out string outRefused)
	{
		outRefused = string.Empty;
		if (!QM_Authority.IsAuthority())
			return false;

		string loaded;
		if (QM_Config.ReloadFile())
		{
			QM_SourceRegistry.ClearResolved();
			QM_SpawnService.Reload();
			QM_Radio.Init();
			loaded = Add(loaded, FILE_CONFIG);
		}
		else
		{
			outRefused = Add(outRefused, FILE_CONFIG);
		}

		if (QM_RoleStore.ReloadFile())
		{
			QM_RoleService.PublishRoles();
			loaded = Add(loaded, FILE_ROLES);
		}
		else
		{
			outRefused = Add(outRefused, FILE_ROLES);
		}

		// The rule context reads quartermaster.json too, so the whitelist is rebuilt even if only that file changed
		if (QM_RuleStore.ReloadFile())
		{
			SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
			if (gameMode)
				gameMode.QM_SetExtraItems_S(QM_ExtraItems.LoadSpec());

			loaded = Add(loaded, FILE_WHITELIST);
		}
		else
		{
			outRefused = Add(outRefused, FILE_WHITELIST);
		}

		if (QM_LoadoutStore.ReloadFile())
			loaded = Add(loaded, FILE_LOADOUTS);
		else
			outRefused = Add(outRefused, FILE_LOADOUTS);

		// Item and spawn rules and locker offers depend on all four files
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			QM_SpawnService.Publish(playerId);
			QM_LockerService.SendOfferToPlayer(playerId);
		}

		string by = "server";
		if (byPlayerId > 0)
			by = string.Format("player %1 (%2)", byPlayerId, GetGame().GetPlayerManager().GetPlayerName(byPlayerId));

		if (outRefused.IsEmpty())
		{
			QM_Log.Info("Config", "QM_Config_Reloaded", string.Format("%1 reloaded %2", by, loaded));
			return true;
		}

		QM_Log.Warn("Config", "QM_Config_Reloaded", string.Format("%1 reloaded %2; kept the previous state of %3 (see QM_Config_Invalid above)", by, loaded, outRefused));
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Add(string list, string file)
	{
		if (list.IsEmpty())
			return file;

		return list + ", " + file;
	}
}
