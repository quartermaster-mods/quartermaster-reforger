//! Keeps the vehicle limits across a restart that continues a save (-loadSessionSave): the save brings the vehicles
//! back with the same persistence ID, so QM stores which ID counts for which faction in
//! $profile:Quartermaster/vehicles-counted.json, as QM_LockerStore does for lockers. Not a file to edit.
class QM_VehicleStore
{
	static const string FILE = "$profile:Quartermaster/vehicles-counted.json";
	protected static const int VERSION = 1;
	protected static const int SAVE_DELAY_MS = 2000;
	//! Vehicles of the save may come a little after the system is active: look once more, then forget the rest
	protected static const int LATE_PASS_MS = 60000;

	//! Persistence IDs of the last session that are not found yet, and their factions (same index)
	protected static ref array<string> s_aIds;
	protected static ref array<string> s_aFactions;
	protected static bool s_bActive;

	//------------------------------------------------------------------------------------------------
	//! Server, at game start, after vehicles.json is read
	static void Init()
	{
		s_aIds = {};
		s_aFactions = {};
		s_bActive = false;

		SCR_PersistenceSystem system = SCR_PersistenceSystem.GetScriptedInstance();
		if (!system)
			return;

		Load();
		// SCR_PersistenceSystem.c:67; the state may already be active when QM starts
		system.GetOnStateChanged().Insert(OnStateChanged);
		if (system.GetState() == EPersistenceSystemState.ACTIVE)
			OnActive(system);
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnStateChanged(EPersistenceSystemState oldState, EPersistenceSystemState newState)
	{
		if (newState == EPersistenceSystemState.ACTIVE)
			OnActive(PersistenceSystem.GetInstance());
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnActive(PersistenceSystem system)
	{
		if (!system || s_bActive)
			return;

		s_bActive = true;
		if (s_aIds.IsEmpty())
			return;

		// A new playthrough: the stored vehicles belonged to the old one
		if (!system.WasDataLoaded())
		{
			s_aIds.Clear();
			s_aFactions.Clear();
			Save();
			return;
		}

		Restore(false);
		if (!s_aIds.IsEmpty())
			GetGame().GetCallqueue().CallLater(Restore, LATE_PASS_MS, false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Counts the vehicles that are back. \param last also forget the ones that are not
	protected static void Restore(bool last)
	{
		PersistenceSystem system = PersistenceSystem.GetInstance();
		if (!system)
			return;

		int restored;
		for (int i = s_aIds.Count() - 1; i >= 0; i--)
		{
			UUID id = s_aIds[i];
			IEntity entity = IEntity.Cast(system.FindById(id));
			if (!entity || !entity.GetPrefabData())
				continue;

			QM_VehicleRules.Get().Register(entity, entity.GetPrefabData().GetPrefabName(), s_aFactions[i]);
			s_aIds.RemoveOrdered(i);
			s_aFactions.RemoveOrdered(i);
			restored++;
		}

		QM_Log.Info("Vehicles", "QM_VehicleStore_Restored", string.Format("%1 vehicles of the save count again, %2 not found", restored, s_aIds.Count()));
		if (!last)
			return;

		s_aIds.Clear();
		s_aFactions.Clear();
		Save();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a vehicle was counted
	static void OnChanged()
	{
		if (!s_aIds || !PersistenceSystem.GetInstance())
			return;

		GetGame().GetCallqueue().Remove(Save);
		GetGame().GetCallqueue().CallLater(Save, SAVE_DELAY_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Load()
	{
		if (!FileIO.FileExists(FILE))
			return;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(FILE))
		{
			QM_Log.Warn("Vehicles", "QM_Config_Invalid", "vehicles-counted.json is not valid JSON, vehicles of the save do not count");
			return;
		}

		int count;
		if (!context.StartArray("vehicles", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			string id;
			string factionKey;
			context.ReadValue("id", id);
			context.ReadValue("faction", factionKey);
			context.EndObject();
			if (factionKey.IsEmpty() || !UUID.IsUUID(id))
				continue;

			s_aIds.Insert(id);
			s_aFactions.Insert(factionKey);
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Save()
	{
		PersistenceSystem system = PersistenceSystem.GetInstance();
		if (!system || !QM_Paths.EnsureDirectory())
			return;

		// The ones still awaited stay in the file
		array<string> ids = {};
		array<string> factions = {};
		ids.Copy(s_aIds);
		factions.Copy(s_aFactions);

		foreach (QM_CountedVehicle counted : QM_VehicleRules.Get().m_aCounted)
		{
			if (!counted.m_Entity)
				continue;

			UUID uuid = system.GetId(counted.m_Entity);
			if (uuid.IsNull())
				continue;

			ids.Insert(uuid);
			factions.Insert(counted.m_sFaction);
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);
		int count = ids.Count();
		context.StartArray("vehicles", count);
		foreach (int n, string id : ids)
		{
			context.StartObject();
			context.WriteValue("id", id);
			context.WriteValue("faction", factions[n]);
			context.EndObject();
		}

		context.EndArray();
		if (!context.SaveToFile(FILE))
			QM_Log.Error("Vehicles", "QM_Config_Invalid", "cannot write " + FILE);
	}
}
