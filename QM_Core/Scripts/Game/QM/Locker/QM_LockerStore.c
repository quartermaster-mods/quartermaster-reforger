//! Keeps Game Master changes to lockers across server restarts (design: Loadout locker, loadouts per locker).
//! Vanilla persistence has no way to add a serializer without overriding its configs
//! (generated/Plugins/Persistence/System/PersistenceSystem.c has no rule registration), so QM keeps its own file,
//! $profile:Quartermaster/lockers.json, keyed by the persistence ID of the locker (PersistenceSystem.GetId). The
//! vanilla save brings the locker back with the same ID; QM then applies the stored settings.
//! Without the vanilla persistence system nothing is stored; other persistence mods can store the settings
//! themselves through QM_Api.GetLockerState and SetLockerState.
class QM_LockerStore
{
	static const string FILE = "$profile:Quartermaster/lockers.json";
	protected static const int VERSION = 1;

	//! Lockers spawned by the save may come a little after the system is active: apply and prune once more later
	protected static const int LATE_PASS_MS = 60000;

	//! Wait after a change before writing, so the two attributes of one dialog cause one write
	protected static const int SAVE_DELAY_MS = 2000;

	//! persistence ID -> QM_LockerComponent.Encode()
	protected static ref map<string, string> s_mStates;
	protected static bool s_bApplying;
	protected static bool s_bActive;

	//------------------------------------------------------------------------------------------------
	//! Server, at game start
	static void Init()
	{
		s_mStates = new map<string, string>();
		Load();

		SCR_PersistenceSystem system = SCR_PersistenceSystem.GetScriptedInstance();
		if (!system)
		{
			QM_Log.Info("Locker", "QM_LockerStore_Off", "no persistence system: Game Master changes to lockers last until the restart");
			return;
		}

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

		// A new playthrough: the stored settings belonged to the old one
		if (!system.WasDataLoaded())
		{
			if (!s_mStates.IsEmpty())
			{
				QM_Log.Info("Locker", "QM_LockerStore_Cleared", string.Format("new playthrough, %1 stored locker settings dropped", s_mStates.Count()));
				s_mStates.Clear();
				Save();
			}

			return;
		}

		ApplyAll(false);
		GetGame().GetCallqueue().CallLater(ApplyAll, LATE_PASS_MS, false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Applies stored settings to the lockers in the world. \param prune also drop entries no locker uses
	protected static void ApplyAll(bool prune)
	{
		PersistenceSystem system = PersistenceSystem.GetInstance();
		if (!system)
			return;

		array<QM_LockerComponent> lockers = {};
		QM_LockerComponent.GetAll(lockers);
		set<string> seen = new set<string>();
		int applied;

		s_bApplying = true;
		foreach (QM_LockerComponent locker : lockers)
		{
			string id = GetId(system, locker, false);
			if (id.IsEmpty())
				continue;

			seen.Insert(id);
			string state;
			if (!s_mStates.Find(id, state) || state == locker.Encode())
				continue;

			if (locker.Decode(state))
				applied++;
		}

		s_bApplying = false;

		if (applied > 0)
			QM_Log.Info("Locker", "QM_LockerStore_Applied", string.Format("settings of %1 lockers restored", applied));

		if (!prune)
			return;

		array<string> stale = {};
		foreach (string id, string state : s_mStates)
		{
			if (!seen.Contains(id))
				stale.Insert(id);
		}

		foreach (string id : stale)
		{
			s_mStates.Remove(id);
		}

		if (!stale.IsEmpty())
		{
			QM_Log.Info("Locker", "QM_LockerStore_Pruned", string.Format("%1 entries without a locker removed", stale.Count()));
			Save();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \param track start tracking an untracked locker, so it gets an ID (PersistenceSystem.StartTracking)
	//! \return the persistence ID, empty if the locker has none
	protected static string GetId(notnull PersistenceSystem system, notnull QM_LockerComponent locker, bool track)
	{
		IEntity owner = locker.GetOwner();
		UUID id = system.GetId(owner);
		if (id.IsNull() && track && system.StartTracking(owner, false))
			id = system.GetId(owner);

		if (id.IsNull())
			return string.Empty;

		return id;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called by QM_LockerComponent.SetState
	static void OnLockerChanged(notnull QM_LockerComponent locker)
	{
		if (s_bApplying || !s_mStates)
			return;

		PersistenceSystem system = PersistenceSystem.GetInstance();
		if (!system)
			return;

		string id = GetId(system, locker, true);
		if (id.IsEmpty())
		{
			QM_Log.Info("Locker", "QM_LockerStore_NoId", string.Format("the locker at %1 is not persistent, its settings last until the restart", locker.GetOwner().GetOrigin()));
			return;
		}

		string state = locker.Encode();
		if (state.IsEmpty())
			s_mStates.Remove(id);
		else
			s_mStates.Set(id, state);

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
			QM_Log.Warn("Locker", "QM_Config_Invalid", "lockers.json is not valid JSON, stored locker settings are ignored");
			return;
		}

		int count;
		if (!context.StartArray("lockers", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			string id;
			string state;
			context.ReadValue("id", id);
			context.ReadValue("state", state);
			context.EndObject();

			if (!id.IsEmpty() && !state.IsEmpty())
				s_mStates.Set(id, state);
		}

		context.EndArray();
		QM_Log.Info("Locker", "QM_LockerStore_Loaded", string.Format("%1 stored locker settings", s_mStates.Count()));
	}

	//------------------------------------------------------------------------------------------------
	protected static void Save()
	{
		if (!s_mStates || !QM_Paths.EnsureDirectory())
			return;

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);
		int count = s_mStates.Count();
		context.StartArray("lockers", count);
		foreach (string id, string state : s_mStates)
		{
			context.StartObject();
			context.WriteValue("id", id);
			context.WriteValue("state", state);
			context.EndObject();
		}

		context.EndArray();
		if (!context.SaveToFile(FILE))
			QM_Log.Error("Locker", "QM_Config_Invalid", "cannot write " + FILE);
	}
}
