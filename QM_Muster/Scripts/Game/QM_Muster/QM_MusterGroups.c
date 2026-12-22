//! One group of groups.json
class QM_MusterGroup : Managed
{
	string m_sId;
	string m_sFaction;
	string m_sName;
	string m_sDescription;
	//! Most members; 0: as the group prefab allows
	int m_iSize;
	//! Frequencies in kHz, channel 1 first
	ref array<int> m_aFrequencies = {};
	//! Identity IDs (or, on servers without backend, player names) that may join; empty: everyone of the faction
	ref array<string> m_aAllowed = {};

	//------------------------------------------------------------------------------------------------
	bool IsRestricted()
	{
		return !m_aAllowed.IsEmpty();
	}
}

//------------------------------------------------------------------------------------------------
//! QM Muster layer 1 (design: QM Muster, groups and radio first): the groups of $profile:Quartermaster/groups.json,
//! built at game start through the vanilla groups API, with names, sizes, several frequencies and access lists.
//! Registered as groups provider "muster"; active when quartermaster.json has "sources": {"groups": "muster"}.
//! Players pick their group in the vanilla group menu.
class QM_MusterGroups : QM_GroupProvider
{
	static const string ID = "muster";
	static const string FILE = "$profile:Quartermaster/groups.json";
	protected static const int VERSION = 1;

	//! Remove the scenario's empty groups of every faction groups.json names
	bool m_bReplaceVanillaGroups = true;
	//! Players may create groups of their own in the group menu
	bool m_bAllowPlayerGroups = false;
	ref array<ref QM_MusterGroup> m_aGroups = {};

	//! Group ID (SCR_AIGroup.GetGroupID) -> its entry, for the groups this provider built
	protected ref map<int, QM_MusterGroup> m_mByGroupId = new map<int, QM_MusterGroup>();
	//! Scenario groups the last Build removed
	int m_iRemoved;

	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "QM Muster groups (groups.json)";
	}

	//------------------------------------------------------------------------------------------------
	//! Reads a groups file; entries with problems are skipped and logged.
	//! \return false if the file is missing or not valid JSON
	bool Load(string path)
	{
		m_aGroups.Clear();
		if (!FileIO.FileExists(path))
		{
			QM_Log.Warn("Muster", "QM_Muster_NoGroups", string.Format("%1 is missing, no groups are built", path));
			return false;
		}

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(path))
		{
			QM_Log.Error("Muster", "QM_Config_Invalid", string.Format("%1 is not valid JSON, no groups are built", FilePath.StripPath(path)));
			return false;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Muster", "QM_Config_Invalid", string.Format("%1 version %2 is newer than this QM Muster (%3), no groups are built", FilePath.StripPath(path), version, VERSION));
			return false;
		}

		bool flag;
		if (context.ReadValue("replaceVanillaGroups", flag))
			m_bReplaceVanillaGroups = flag;

		if (context.ReadValue("allowPlayerGroups", flag))
			m_bAllowPlayerGroups = flag;

		int count;
		if (!context.StartArray("groups", count))
		{
			QM_Log.Warn("Muster", "QM_Config_Invalid", "groups.json has no 'groups' list");
			return true;
		}

		set<string> ids = new set<string>();
		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_MusterGroup group = new QM_MusterGroup();
			context.ReadValue("id", group.m_sId);
			context.ReadValue("faction", group.m_sFaction);
			context.ReadValue("name", group.m_sName);
			context.ReadValue("description", group.m_sDescription);

			int size;
			if (context.ReadValue("size", size))
				group.m_iSize = Math.Max(0, size);

			array<float> mhz = {};
			if (context.ReadValue("frequenciesMHz", mhz) && mhz)
			{
				foreach (float each : mhz)
				{
					int khz = Math.Round(each * 1000);
					if (khz > 0)
						group.m_aFrequencies.Insert(khz);
				}
			}

			array<string> allowed = {};
			if (context.ReadValue("allowedIdentities", allowed) && allowed)
			{
				foreach (string entry : allowed)
				{
					entry.TrimInPlace();
					if (!entry.IsEmpty())
						group.m_aAllowed.Insert(entry);
				}
			}

			context.EndObject();

			string problem;
			if (group.m_sId.IsEmpty())
				problem = "no id";
			else if (ids.Contains(group.m_sId))
				problem = "id '" + group.m_sId + "' is used twice";
			else if (group.m_sFaction.IsEmpty())
				problem = "no faction";
			else if (group.m_sName.IsEmpty())
				problem = "no name";

			if (!problem.IsEmpty())
			{
				QM_Log.Warn("Muster", "QM_Config_Invalid", string.Format("groups.json entry %1 skipped: %2", i + 1, problem));
				continue;
			}

			ids.Insert(group.m_sId);
			m_aGroups.Insert(group);
		}

		context.EndArray();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStart()
	{
		if (!Load(FILE))
			return;

		Build();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: creates every group of the file (SCR_GroupsManagerComponent.CreateNewPlayableGroup :1252, set up as
	//! SCR_GroupPreset.SetupGroup does, SCR_GroupPreset.c:41-53), then removes the scenario's empty groups of the
	//! same factions and closes new player groups as the file says
	void Build()
	{
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		FactionManager factions = GetGame().GetFactionManager();
		if (!manager || !factions)
		{
			QM_Log.Warn("Muster", "QM_Muster_NoGroupsManager", "the game mode has no groups manager or faction manager, groups.json is not used");
			return;
		}

		// First, so no group without a frequency of its own gets one that another entry names
		ClaimFrequencies();

		set<Faction> touched = new set<Faction>();
		set<SCR_AIGroup> built = new set<SCR_AIGroup>();
		int restricted;
		foreach (QM_MusterGroup entry : m_aGroups)
		{
			Faction faction = factions.GetFactionByKey(entry.m_sFaction);
			if (!faction)
			{
				QM_Log.Warn("Muster", "QM_Config_Invalid", string.Format("groups.json group '%1': faction '%2' is not in this scenario, skipped", entry.m_sId, entry.m_sFaction));
				continue;
			}

			SCR_AIGroup group = manager.CreateNewPlayableGroup(faction);
			if (!group)
			{
				QM_Log.Warn("Muster", "QM_Muster_GroupFailed", string.Format("group '%1' could not be created", entry.m_sId));
				continue;
			}

			m_mByGroupId.Set(group.GetGroupID(), entry);
			group.SetCustomName(entry.m_sName, 0);
			group.SetCustomDescription(entry.m_sDescription, 0);
			group.QM_SetRestricted(entry.IsRestricted());
			if (entry.m_iSize > 0)
				group.SetMaxGroupMembers(entry.m_iSize);

			if (!entry.m_aFrequencies.IsEmpty())
			{
				// The automatic frequency goes back to the pool (SCR_GroupsManagerComponent.c:705-716)
				manager.ReleaseFrequency(group.GetRadioFrequency(), faction);
				group.SetRadioFrequency(entry.m_aFrequencies[0]);
			}

			// Stays when empty, like the vanilla predefined groups (SCR_GroupsManagerComponent.c:256)
			group.SetCanDeleteIfNoPlayer(false);
			touched.Insert(faction);
			built.Insert(group);
			if (entry.IsRestricted())
				restricted++;
		}

		int removed;
		if (m_bReplaceVanillaGroups)
		{
			foreach (Faction faction : touched)
			{
				array<SCR_AIGroup> groups = manager.GetPlayableGroupsByFaction(faction);
				if (!groups)
					continue;

				foreach (SCR_AIGroup group : groups)
				{
					if (group && !built.Contains(group) && group.GetPlayerCount() == 0)
					{
						manager.DeleteGroupDelayed(group);
						removed++;
					}
				}
			}
		}

		m_iRemoved = removed;
		// Again a moment later: the removed scenario groups release their frequencies, and tracking may start late
		KeepOutOfSave();
		GetGame().GetCallqueue().CallLater(AfterBuild, 1000, false);
		if (!m_bAllowPlayerGroups)
			manager.SetNewGroupsAllowed(false);

		QM_Log.Info("Muster", "QM_Muster_GroupsBuilt", string.Format("%1 groups from groups.json (%2 with an access list), %3 scenario groups removed, player groups %4", built.Count(), restricted, removed, m_bAllowPlayerGroups));
	}

	//------------------------------------------------------------------------------------------------
	protected void AfterBuild()
	{
		ClaimFrequencies();
		KeepOutOfSave();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: reserves every frequency of the file, so vanilla hands none of them to another group
	//! (SCR_GroupsManagerComponent.ClaimFrequency :1437; claiming twice does no harm)
	protected void ClaimFrequencies()
	{
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		FactionManager factions = GetGame().GetFactionManager();
		if (!manager || !factions)
			return;

		foreach (QM_MusterGroup entry : m_aGroups)
		{
			Faction faction = factions.GetFactionByKey(entry.m_sFaction);
			if (!faction)
				continue;

			foreach (int frequency : entry.m_aFrequencies)
				manager.ClaimFrequency(frequency, faction);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: groups.json builds these groups at every start. A saved copy would come back beside the new one,
	//! without name and access list (SCR_AIGroupSerializer.c:256-333), so they are left out of the save.
	protected void KeepOutOfSave()
	{
		PersistenceSystem system = PersistenceSystem.GetInstance();
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		if (!system || !manager)
			return;

		foreach (int groupId, QM_MusterGroup entry : m_mByGroupId)
		{
			SCR_AIGroup group = manager.FindGroup(groupId);
			if (group && system.IsTracked(group))
				system.StopTracking(group);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the groups.json entry of a group this provider built, or null
	QM_MusterGroup FindEntry(notnull SCR_AIGroup group)
	{
		return m_mByGroupId.Get(group.GetGroupID());
	}

	//------------------------------------------------------------------------------------------------
	override bool MayJoin(int playerId, notnull SCR_AIGroup group, out string reason)
	{
		QM_MusterGroup entry = FindEntry(group);
		if (!entry || !entry.IsRestricted())
			return true;

		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		string name = GetGame().GetPlayerManager().GetPlayerName(playerId);
		if (IsListed(entry, identity, name))
			return true;

		reason = string.Format("not on the list of '%1' (identity '%2')", entry.m_sId, identity);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! On the list by identity ID; on a server without backend (no identity) by player name, as the role lock does
	static bool IsListed(notnull QM_MusterGroup entry, string identity, string playerName)
	{
		if (!identity.IsEmpty())
			return entry.m_aAllowed.Contains(identity);

		return !playerName.IsEmpty() && entry.m_aAllowed.Contains(playerName);
	}

	//------------------------------------------------------------------------------------------------
	override bool IsRestricted(notnull SCR_AIGroup group)
	{
		QM_MusterGroup entry = FindEntry(group);
		return entry && entry.IsRestricted();
	}

	//------------------------------------------------------------------------------------------------
	override void GetFrequencies(notnull SCR_AIGroup group, notnull array<int> outKHz)
	{
		QM_MusterGroup entry = FindEntry(group);
		if (!entry || entry.m_aFrequencies.IsEmpty())
		{
			super.GetFrequencies(group, outKHz);
			return;
		}

		outKHz.Copy(entry.m_aFrequencies);
	}
}
