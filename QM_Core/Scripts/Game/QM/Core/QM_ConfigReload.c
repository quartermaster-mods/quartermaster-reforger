//! What add-ons read again in a reload (QM_ConfigReload.GetOnReload)
class QM_ReloadReport : Managed
{
	ref array<string> m_aLoaded = {};
	//! Files that kept their old state
	ref array<string> m_aRefused = {};
}

void QM_ReloadMethod(QM_ReloadReport report);
typedef func QM_ReloadMethod;
typedef ScriptInvokerBase<QM_ReloadMethod> QM_ReloadInvoker;

//! Reads the QM files again during the mission (design: Reload the QM files at runtime, planned for 1.9.1).
//! Called by the Game Master action, the settings page and the setup assistant. Each file is loaded into a new
//! store first; a file that does not parse or fails its checks keeps the old state and is named in the log.
//! What follows a reload:
//! - quartermaster.json: values, spawn rules and provider choice (sources.*) apply at once.
//! - roles.json: the role slots are published again; factions already in the table keep their place.
//! - whitelist.json and arsenal.json: rules rebuilt and sent to every player; new extra items are added, removed
//!   ones taken out of the crates again (QM_ExtraItems.Apply).
//! - loadouts.json: offers pushed to every player, as after a capture.
//! - files of add-ons (vehicles.json): GetOnReload.
class QM_ConfigReload
{
	protected static ref QM_ReloadInvoker s_OnReload;

	//------------------------------------------------------------------------------------------------
	//! Server: an add-on reads its own files here and names each one in the report
	static QM_ReloadInvoker GetOnReload()
	{
		if (!s_OnReload)
			s_OnReload = new QM_ReloadInvoker();

		return s_OnReload;
	}

	static const string FILE_CONFIG = "quartermaster.json";
	static const string FILE_ROLES = "roles.json";
	static const string FILE_WHITELIST = "whitelist.json";
	static const string FILE_LOADOUTS = "loadouts.json";

	//------------------------------------------------------------------------------------------------
	//! Server: reloads every QM file. \param byPlayerId the Game Master who asked, 0 for the server itself
	//! \param outRefused the files that kept their old state, comma separated
	//! \return true if every file loaded
	//! \param withConfig false: quartermaster.json is not read again, so values changed live on the settings page stay
	//! (the setup page writes only roles.json; Ben, 10 December 2026: "Apply setup" dropped the live values)
	static bool ReloadAll_S(int byPlayerId, out string outRefused, bool withConfig = true)
	{
		outRefused = string.Empty;
		if (!QM_Authority.IsAuthority())
			return false;

		// System.GetTickCount as in SCR_FloatersFinderPlugin.c:116-118
		int start = System.GetTickCount();

		string loaded;
		if (withConfig)
		{
			if (QM_Config.ReloadFile())
				loaded = Add(loaded, FILE_CONFIG);
			else
				outRefused = Add(outRefused, FILE_CONFIG);
		}

		if (QM_RoleStore.ReloadFile())
		{
			loaded = Add(loaded, FILE_ROLES);
		}
		else
		{
			outRefused = Add(outRefused, FILE_ROLES);
		}

		// The rule context reads quartermaster.json too, so the whitelist is rebuilt even if only that file changed;
		// arsenal.json first, the whitelist lays it over its profiles
		QM_ArsenalBrowser.ReloadFile();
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

		if (s_OnReload)
		{
			QM_ReloadReport report = new QM_ReloadReport();
			s_OnReload.Invoke(report);
			foreach (string file : report.m_aLoaded)
				loaded = Add(loaded, file);

			foreach (string file : report.m_aRefused)
				outRefused = Add(outRefused, file);
		}

		ApplyAll_S();

		string by = "server";
		if (byPlayerId > 0)
			by = string.Format("player %1 (%2)", byPlayerId, GetGame().GetPlayerManager().GetPlayerName(byPlayerId));

		if (outRefused.IsEmpty())
		{
			QM_Log.Info("Config", "QM_Config_Reloaded", string.Format("%1 reloaded %2 in %3 ms", by, loaded, System.GetTickCount() - start));
			return true;
		}

		QM_Log.Warn("Config", "QM_Config_Reloaded", string.Format("%1 reloaded %2 in %3 ms; kept the previous state of %4 (see QM_Config_Invalid above)", by, loaded, System.GetTickCount() - start, outRefused));
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: makes the current state of all stores count, after a reload or a change on the Game Master's
	//! settings page: provider choice, spawn rules, radio, rule switches, role slots and rules, then every
	//! player's item and spawn rules and locker offer.
	static void ApplyAll_S()
	{
		if (!QM_Authority.IsAuthority())
			return;

		int start = System.GetTickCount();
		QM_SourceRegistry.ClearResolved();
		QM_SpawnService.Reload();
		QM_Radio.Init();
		QM_RuleStore.Get().ResetContext();
		QM_RoleService.PublishRoles();

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			QM_SpawnService.Publish(playerId);
			QM_LockerService.SendOfferToPlayer(playerId);
		}

		QM_Log.Info("Config", "QM_Config_Applied", string.Format("applied the current state in %1 ms (%2 players)", System.GetTickCount() - start, players.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: one ApplyAll_S shortly after a batch of settings changes (the attribute dialog writes every changed
	//! attribute one after the other when the Game Master confirms)
	static void ScheduleApply_S()
	{
		GetGame().GetCallqueue().Remove(ApplyAll_S);
		GetGame().GetCallqueue().CallLater(ApplyAll_S, 200, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: writes quartermaster.json once after a confirmation of the settings page (the dialog writes every changed
	//! attribute one after the other), keeping the previous file as quartermaster.json.bak
	static void ScheduleSave_S(int byPlayerId)
	{
		s_iSaveBy = byPlayerId;
		GetGame().GetCallqueue().Remove(Save_S);
		GetGame().GetCallqueue().CallLater(Save_S, 200, false);
	}

	protected static int s_iSaveBy;

	//------------------------------------------------------------------------------------------------
	protected static void Save_S()
	{
		int playerId = s_iSaveBy;
		bool saved = QM_Config.Get().SaveWithBackup();
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (saved)
			QM_Log.Info("Config", "QM_Config_Saved", string.Format("player %1 (%2) saved the QM settings to quartermaster.json (previous file: quartermaster.json.bak)", playerId, GetGame().GetPlayerManager().GetPlayerName(playerId)));
		else
			QM_Log.Error("Config", "QM_Config_Saved", string.Format("player %1 could not save quartermaster.json", playerId));

		if (!controller)
			return;

		if (saved)
			controller.QM_Notify("QM_Config_SavedNotice");
		else
			controller.QM_Notify("QM_Config_SaveFailedNotice");
	}

	//------------------------------------------------------------------------------------------------
	protected static string Add(string list, string file)
	{
		if (list.IsEmpty())
			return file;

		return list + ", " + file;
	}
}
