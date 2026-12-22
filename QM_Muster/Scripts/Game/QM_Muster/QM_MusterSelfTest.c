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
		{
			GetGame().GetCallqueue().CallLater(RunGroupsCase, 5000, false);
			GetGame().GetCallqueue().CallLater(RunVehiclesCase, 7000, false);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! vehicles.json: a parent prefab covers its children, a path part matches, role lists and limits hold per
	//! faction, a deleted vehicle frees its place, a "*" rule counts each faction on its own
	protected static void RunVehiclesCase()
	{
		string path = "$profile:Quartermaster/selftest-vehicles.json";
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (!file)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster vehicles: cannot write " + path);
			return;
		}

		// M998_covered.et inherits M998_covered_base.et (M998_covered.et:1)
		file.WriteLine("{\"version\": 1, \"rules\": [");
		file.WriteLine("{\"id\": \"trucks\", \"name\": \"Trucks\", \"faction\": \"US\", \"vehicles\": [\"{6DC12F2E2E9F2525}Prefabs/Vehicles/Wheeled/M998/M998_covered_base.et\"], \"limit\": 1},");
		file.WriteLine("{\"id\": \"armed\", \"vehicles\": [\"wheeled/m998/m1025\"], \"roles\": [\"selftest_crew\"], \"limit\": 1},");
		file.WriteLine("{\"id\": \"\", \"vehicles\": [\"x\"]}");
		file.WriteLine("]}");
		file.Close();

		ResourceName covered = "{B55C6990A6A9411B}Prefabs/Vehicles/Wheeled/M998/M998_covered.et";
		ResourceName armed = "{4A71F755A4513227}Prefabs/Vehicles/Wheeled/M998/M1025.et";
		QM_VehicleRules rules = new QM_VehicleRules();
		bool parsed = rules.Load(path) && rules.m_aRules.Count() == 2;
		FileIO.DeleteFile(path);

		string key, p1, p2;
		bool freeFirst = rules.MayRequest(covered, "US", "rifleman", key, p1, p2);

		IEntity truck = GetGame().SpawnEntityPrefab(Resource.Load(covered), GetGame().GetWorld());
		if (truck)
			rules.Register(truck, covered, "US");

		bool limited = !rules.MayRequest(covered, "US", "rifleman", key, p1, p2) && key == "QM_Vehicle_Limit" && p1 == "Trucks" && p2 == "1";
		bool otherFaction = rules.MayRequest(covered, "USSR", "rifleman", key, p1, p2);

		if (truck)
			SCR_EntityHelper.DeleteEntityAndChildren(truck);

		bool freedAgain = rules.MayRequest(covered, "US", "rifleman", key, p1, p2);

		bool roleRefused = !rules.MayRequest(armed, "US", "rifleman", key, p1, p2) && key == "QM_Vehicle_RoleOnly" && p1 == "armed";
		bool roleAllowed = rules.MayRequest(armed, "USSR", "selftest_crew", key, p1, p2);

		string result = string.Format("parsed %1, free %2, limit %3, other faction %4, freed after delete %5, role refused %6, role allowed %7", parsed, freeFirst, limited, otherFaction, freedAgain, roleRefused, roleAllowed);
		if (parsed && freeFirst && limited && otherFaction && freedAgain && roleRefused && roleAllowed)
			QM_Log.Info("Test", "QM_SelfTest_MusterVehicles", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster vehicles: " + result);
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
		file.WriteLine("{\"id\": \"\", \"faction\": \"US\", \"name\": \"no id\"},");
		file.WriteLine("{\"id\": \"ghost\", \"faction\": \"NOPE\", \"name\": \"unknown faction\"}");
		file.WriteLine("]}");
		file.Close();

		QM_MusterGroups provider = new QM_MusterGroups();
		bool loaded = provider.Load(FILE);
		bool parsed = loaded && provider.m_aGroups.Count() == 3 && !provider.m_bAllowPlayerGroups;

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
		GetGame().GetCallqueue().CallLater(CheckGroupsCase, 500, false, provider, parsed);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CheckGroupsCase(QM_MusterGroups provider, bool parsed)
	{
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		array<SCR_AIGroup> groups = manager.GetPlayableGroupsByFaction(us);

		SCR_AIGroup hq;
		SCR_AIGroup alpha;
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
		bool closed = !manager.GetNewGroupsAllowed();

		// With this provider in charge, vanilla's first group with room skips the HQ (built first, access list)
		QM_Config config = QM_Config.Get();
		string sourceBefore = config.GetSettingText("sources.groups");
		QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_GROUPS, "muster-selftest", provider);
		config.SetSettingText("sources.groups", "muster-selftest");
		QM_SourceRegistry.ClearResolved();
		SCR_AIGroup first = manager.GetFirstNotFullForFaction(us, null, true);
		bool skipped = first && first != hq;
		config.SetSettingText("sources.groups", sourceBefore);
		QM_SourceRegistry.ClearResolved();

		// Clean up: the test groups go, player groups are allowed again
		if (hq)
			manager.DeleteGroupDelayed(hq);

		if (alpha)
			manager.DeleteGroupDelayed(alpha);

		manager.SetNewGroupsAllowed(true);
		FileIO.DeleteFile(FILE);

		string result = string.Format("parsed %1, built %2, scenario groups replaced %3 (left %4), restricted %5, listed %6, two frequencies %7, player groups closed %8, auto join skips the HQ %9", parsed, built, replaced, others, restricted, listed, radio, closed, skipped);
		if (parsed && built && replaced && restricted && listed && radio && closed && skipped)
			QM_Log.Info("Test", "QM_SelfTest_MusterGroups", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "muster groups: " + result);
	}
}
#endif
