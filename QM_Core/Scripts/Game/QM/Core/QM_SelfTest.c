//! Development self-test, only active with the startup parameter -qmSelfTest (never on a normal server).
//! Runs the server side of the locker without players: capture a spawned rifleman, store the loadout in
//! loadouts.json, read the file again, compute the Conflict cost and apply the loadout to a spawned MG gunner.
//! Use it with a test profile only: it adds a loadout "SelfTest Rifleman" to that profile's loadouts.json.
class QM_SelfTest
{
	protected static const ResourceName RIFLEMAN = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const ResourceName MACHINE_GUNNER = "{1623EA3AEFACA0E4}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_MG.et";

	//! Conflict role prefabs: the grenadier overrides a storage that the light anti-tank soldier does not (failed in the M2 test)
	protected static const ResourceName CAMPAIGN_GRENADIER = "{3E18CC9634468249}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_GL.et";
	protected static const ResourceName CAMPAIGN_ANTI_TANK = "{9F4976C06FD1C839}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_LAT.et";

	//------------------------------------------------------------------------------------------------
	static void RunIfRequested()
	{
		string value;
		if (!System.GetCLIParam("qmSelfTest", value))
			return;

		QM_Log.Warn("Test", "QM_SelfTest_Start", "-qmSelfTest is set; running the locker self-test in 2 seconds");
		GetGame().GetCallqueue().CallLater(Run, 2000, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Run()
	{
		IEntity source = Spawn(RIFLEMAN, Vector(1175, 2, 3275));
		IEntity target = Spawn(MACHINE_GUNNER, Vector(1178, 2, 3275));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not spawn the test characters");
			return;
		}

		string data = QM_LoadoutApplier.Capture(source);
		if (data.IsEmpty())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "capture returned an empty string");
			return;
		}

		QM_Loadout added = QM_LoadoutStore.Get().Add("SelfTest Rifleman", "US", SCR_ResourceNameUtils.GetPrefabName(source), data);
		if (!added)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not write loadouts.json");
			return;
		}

		// Read the file again, so the escaped loadout string goes through a real write and read
		QM_LoadoutStore.Get().Reload();
		QM_Loadout reloaded;
		array<QM_Loadout> usLoadouts = {};
		QM_LoadoutStore.Get().GetForFaction("US", 1000, usLoadouts);
		foreach (QM_Loadout loadout : usLoadouts)
		{
			if (loadout.m_sId == added.m_sId)
				reloaded = loadout;
		}

		if (!reloaded)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadout %1 is missing after reading the file again", added.m_sId));
			return;
		}

		if (reloaded.m_sData != data)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadout data changed in the file round trip (%1 -> %2 characters)", data.Length(), reloaded.m_sData.Length()));
			return;
		}

		QM_Log.Info("Test", "QM_SelfTest_RoundTrip", string.Format("loadout %1 survived write and read (%2 characters)", reloaded.m_sId, data.Length()));

		SCR_Faction us = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey("US"));
		QM_Log.Info("Test", "QM_SelfTest_Cost", string.Format("vanilla supply cost of the loadout: %1", QM_CostService.ComputeCost(reloaded.m_sData, us)));

		string report;
		bool applied = QM_LoadoutApplier.Apply(target, reloaded.m_sData, report);
		QM_Log.Info("Test", "QM_SelfTest_Apply", string.Format("applied to the MG gunner: %1 (%2); the target/actual check follows", applied, report));

		RunCrossPrefabCase(CAMPAIGN_GRENADIER, CAMPAIGN_ANTI_TANK, Vector(1175, 2, 3280));
	}

	//------------------------------------------------------------------------------------------------
	//! Capture on one character prefab, apply to another, without the file
	protected static void RunCrossPrefabCase(ResourceName sourcePrefab, ResourceName targetPrefab, vector position)
	{
		IEntity source = Spawn(sourcePrefab, position);
		IEntity target = Spawn(targetPrefab, position + Vector(3, 0, 0));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not spawn the cross-prefab characters");
			return;
		}

		string data = QM_LoadoutApplier.Capture(source);
		DumpToFile("$profile:Quartermaster/selftest_source.json", data);
		DumpToFile("$profile:Quartermaster/selftest_target_before.json", QM_LoadoutApplier.Capture(target));
		string problem;
		string remapped = QM_LoadoutApplier.RemapCharacterStorages(data, target, problem);
		QM_Log.Info("Test", "QM_SelfTest_Remap", string.Format("%1 -> %2: remap %3 %4", FilePath.StripPath(sourcePrefab), FilePath.StripPath(targetPrefab), !remapped.IsEmpty(), problem));

		string report;
		bool applied = QM_LoadoutApplier.Apply(target, data, report);
		QM_Log.Info("Test", "QM_SelfTest_Apply", string.Format("cross-prefab apply: %1 (%2); the target/actual check follows", applied, report));
	}

	//------------------------------------------------------------------------------------------------
	protected static void DumpToFile(string path, string content)
	{
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (!file)
			return;

		file.Write(content);
		file.Close();
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity Spawn(ResourceName prefab, vector position)
	{
		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		spawnParams.Transform[3] = position;
		return GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetGame().GetWorld(), spawnParams);
	}
}
