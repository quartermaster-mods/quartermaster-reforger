//! Compiled only with -scrDefine QM_SELFTEST and run with -qmSelfTest, like QM Core's self-test
#ifdef QM_SELFTEST
class QM_VehiclesSelfTest
{
	//------------------------------------------------------------------------------------------------
	static void RunIfRequested()
	{
		string value;
		if (System.GetCLIParam("qmSelfTest", value))
			GetGame().GetCallqueue().CallLater(RunRulesCase, 7000, false);
	}

	//------------------------------------------------------------------------------------------------
	//! vehicles.json: a parent prefab covers its children, a path part matches, role lists and limits hold per
	//! faction, a deleted vehicle frees its place, a "*" rule counts each faction on its own
	protected static void RunRulesCase()
	{
		string path = "$profile:Quartermaster/selftest-vehicles.json";
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (!file)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "vehicles: cannot write " + path);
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
			QM_Log.Info("Test", "QM_SelfTest_Vehicles", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "vehicles: " + result);
	}
}
#endif
