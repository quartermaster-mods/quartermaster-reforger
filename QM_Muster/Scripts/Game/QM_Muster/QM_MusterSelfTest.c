//! Compiled only with -scrDefine QM_SELFTEST and run with -qmSelfTest, like QM Core's self-test
#ifdef QM_SELFTEST
class QM_MusterSelfTest
{
	protected static const string FILE = "$profile:Quartermaster/selftest-groups.json";

	//------------------------------------------------------------------------------------------------
	static void RunIfRequested()
	{
		string value;
		if (System.GetCLIParam("qmSelfTest", value))
			GetGame().GetCallqueue().CallLater(RunGroupsCase, 5000, false);
	}

	//------------------------------------------------------------------------------------------------
	//! groups.json: two US groups (one with two frequencies and an access list), a bad entry and an unknown faction
	//! are skipped; the groups exist with name, size and frequency, the scenario's empty US groups are gone, the
	//! access list holds by identity and, without identity, by name, and the radio gets both frequencies
	protected static void RunGroupsCase()
	{
		QM_Paths.EnsureDirectory();
		FileHandle file = FileIO.OpenFile(FILE, FileMode.WRITE);
		if (!file)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster groups: cannot write " + FILE);
			return;
		}

		file.WriteLine("{\"version\": 1, \"replaceVanillaGroups\": true, \"allowPlayerGroups\": false, \"groups\": [");
		file.WriteLine("{\"id\": \"hq\", \"faction\": \"US\", \"name\": \"QM Test HQ\", \"description\": \"Command\", \"size\": 3, \"frequenciesMHz\": [48.0, 32.5], \"allowedIdentities\": [\"id-1\", \"Tester\"]},");
		file.WriteLine("{\"id\": \"alpha\", \"faction\": \"US\", \"name\": \"QM Test Alpha\", \"size\": 12, \"frequenciesMHz\": [40.0]},");
		file.WriteLine("{\"id\": \"reserve\", \"faction\": \"US\", \"name\": \"QM Test Reserve\"},");
		file.WriteLine("{\"id\": \"\", \"faction\": \"US\", \"name\": \"no id\"},");
		file.WriteLine("{\"id\": \"ghost\", \"faction\": \"NOPE\", \"name\": \"unknown faction\"}");
		file.WriteLine("]}");
		file.Close();

		QM_MusterGroups provider = new QM_MusterGroups();
		bool loaded = provider.Load(FILE);
		bool parsed = loaded && provider.m_aGroups.Count() == 4 && !provider.m_bAllowPlayerGroups;

		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!manager || !us)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster groups: no groups manager or no US faction in the test scenario");
			return;
		}

		// A scenario group of the same faction, empty: groups.json replaces it
		SCR_AIGroup scenarioGroup = manager.CreateNewPlayableGroup(us);
		provider.Build();
		parsed = parsed && scenarioGroup && provider.m_iRemoved >= 1;
		// DeleteGroupDelayed removes the scenario groups on the next frame (SCR_GroupsManagerComponent.c:727)
		GetGame().GetCallqueue().CallLater(CheckGroupsCase, 1500, false, provider, parsed);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CheckGroupsCase(QM_MusterGroups provider, bool parsed)
	{
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		array<SCR_AIGroup> groups = manager.GetPlayableGroupsByFaction(us);

		SCR_AIGroup hq;
		SCR_AIGroup alpha;
		SCR_AIGroup reserve;
		int others;
		if (groups)
		{
			foreach (SCR_AIGroup group : groups)
			{
				if (!group)
					continue;

				QM_MusterGroup entry = provider.FindEntry(group);
				if (!entry)
					others++;
				else if (entry.m_sId == "hq")
					hq = group;
				else if (entry.m_sId == "alpha")
					alpha = group;
				else if (entry.m_sId == "reserve")
					reserve = group;
			}
		}

		bool built = hq && alpha && hq.GetCustomName() == "QM Test HQ" && hq.GetMaxMembers() == 3 && hq.GetRadioFrequency() == 48000 && alpha.GetMaxMembers() == 12;
		bool replaced = others == 0;
		bool restricted = hq && provider.IsRestricted(hq) && alpha && !provider.IsRestricted(alpha);

		QM_MusterGroup hqEntry;
		if (hq)
			hqEntry = provider.FindEntry(hq);

		bool listed = hqEntry && QM_MusterGroups.IsListed(hqEntry, "id-1", "Someone") && !QM_MusterGroups.IsListed(hqEntry, "id-2", "Tester") && QM_MusterGroups.IsListed(hqEntry, string.Empty, "Tester") && !QM_MusterGroups.IsListed(hqEntry, string.Empty, "Someone");

		array<int> frequencies = {};
		if (hq)
			provider.GetFrequencies(hq, frequencies);

		bool radio = frequencies.Count() == 2 && frequencies[0] == 48000 && frequencies[1] == 32500;
		int reserveFrequency;
		if (reserve)
			reserveFrequency = reserve.GetRadioFrequency();

		bool ownFrequency = reserveFrequency > 0 && reserveFrequency != 48000 && reserveFrequency != 32500 && reserveFrequency != 40000;
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		bool unsaved = hq && alpha && (!persistence || (!persistence.IsTracked(hq) && !persistence.IsTracked(alpha)));
		bool flagged = hq && hq.QM_IsRestricted() && alpha && !alpha.QM_IsRestricted();
		bool closed = !manager.GetNewGroupsAllowed();

		// With this provider in charge, vanilla's first group with room skips the HQ (built first, access list)
		QM_Config config = QM_Config.Get();
		string sourceBefore = config.GetSettingText("sources.groups");
		QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_GROUPS, "muster-selftest", provider);
		config.SetSettingText("sources.groups", "muster-selftest");
		QM_SourceRegistry.ClearResolved();
		SCR_AIGroup first = manager.GetFirstNotFullForFaction(us, null, true);
		bool skipped = first && first != hq;
		// What vanilla does on a leader change (SCR_AIGroup.c:1340, 1343)
		bool keepsName;
		if (hq)
		{
			hq.SetCustomName(string.Empty, 0);
			hq.SetCustomDescription(string.Empty, 0);
			keepsName = hq.GetCustomName() == "QM Test HQ" && hq.GetCustomDescription() == "Command";
		}

		config.SetSettingText("sources.groups", sourceBefore);
		QM_SourceRegistry.ClearResolved();

		// Clean up: the test groups go, player groups are allowed again
		if (hq)
			manager.DeleteGroupDelayed(hq);

		if (alpha)
			manager.DeleteGroupDelayed(alpha);

		if (reserve)
			manager.DeleteGroupDelayed(reserve);

		manager.SetNewGroupsAllowed(true);
		FileIO.DeleteFile(FILE);

		string result = string.Format("parsed %1, built %2, scenario groups replaced %3 (left %4), restricted %5, listed %6, two frequencies %7, player groups closed %8, auto join skips the HQ %9", parsed, built, replaced, others, restricted, listed, radio, closed, skipped);
		result += string.Format(", keeps its name %1, reserve on its own frequency %2 (%3 kHz), not saved %4, clients know the list %5", keepsName, ownFrequency, reserveFrequency, unsaved, flagged);
		if (parsed && built && replaced && restricted && listed && radio && closed && skipped && keepsName && ownFrequency && unsaved && flagged)
			QM_Log.Info("Test", "QM_SelfTest_MusterGroups", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster groups: " + result);
	}
}
#endif
