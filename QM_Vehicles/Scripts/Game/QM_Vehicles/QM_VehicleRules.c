//! One rule of vehicles.json: which prefabs it covers, for which faction, who may request them and how many may exist
class QM_VehicleRule : Managed
{
	string m_sId;
	//! Shown in notices; the ID if empty
	string m_sName;
	//! Faction key, or "*" for every faction (each faction then counts on its own)
	string m_sFaction = "*";
	//! A ResourceName ("{GUID}Prefabs/...") matches the prefab and its children; other text matches part of the path
	ref array<string> m_aVehicles = {};
	//! QM role IDs that may request; empty: every role
	ref array<string> m_aRoles = {};
	//! Most vehicles of this rule alive at once per faction; -1: no limit
	int m_iLimit = -1;

	//------------------------------------------------------------------------------------------------
	string DisplayName()
	{
		if (m_sName.IsEmpty())
			return m_sId;

		return m_sName;
	}

	//------------------------------------------------------------------------------------------------
	bool AppliesToFaction(string factionKey)
	{
		return m_sFaction == "*" || m_sFaction == factionKey;
	}
}

//------------------------------------------------------------------------------------------------
//! A requested vehicle and the faction it counts for
class QM_CountedVehicle : Managed
{
	//! Weak: reads as null once the entity is deleted
	IEntity m_Entity;
	ResourceName m_sPrefab;
	string m_sFaction;
}

//------------------------------------------------------------------------------------------------
//! Vehicles per faction and role with limits (design: next feature release, "vehicle selection and limits per
//! faction and role"). Reads $profile:Quartermaster/vehicles.json; checked on the server where a player requests
//! an entity at a vehicle depot or other catalog spawner (QM_VehicleSpawner). Vehicles placed by the Game Master
//! or the mission are not counted and not touched.
class QM_VehicleRules
{
	static const string FILE = "$profile:Quartermaster/vehicles.json";
	protected static const int VERSION = 1;

	protected static ref QM_VehicleRules s_Instance;

	ref array<ref QM_VehicleRule> m_aRules = {};
	//! Everything requested while rules exist; a rule counts what it matches now, so a reload counts right
	ref array<ref QM_CountedVehicle> m_aCounted = {};
	//! Prefab GUID -> the ancestors' GUIDs and paths, read once
	protected ref map<string, ref array<string>> m_mLineage = new map<string, ref array<string>>();

	//------------------------------------------------------------------------------------------------
	//! \return the rules of vehicles.json, read on first use (server)
	static QM_VehicleRules Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_VehicleRules();
			s_Instance.Load(FILE);
		}

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Reads a rules file; without a file nothing is limited. Entries with problems are skipped and logged.
	bool Load(string path)
	{
		m_aRules.Clear();
		if (!FileIO.FileExists(path))
			return false;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(path))
		{
			QM_Log.Error("Vehicles", "QM_Config_Invalid", string.Format("%1 is not valid JSON, vehicles are not limited", FilePath.StripPath(path)));
			return false;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Vehicles", "QM_Config_Invalid", string.Format("%1 version %2 is newer than this QM Vehicles (%3), vehicles are not limited", FilePath.StripPath(path), version, VERSION));
			return false;
		}

		int count;
		if (!context.StartArray("rules", count))
		{
			QM_Log.Warn("Vehicles", "QM_Config_Invalid", "vehicles.json has no 'rules' list");
			return true;
		}

		set<string> ids = new set<string>();
		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			QM_VehicleRule rule = new QM_VehicleRule();
			context.ReadValue("id", rule.m_sId);
			context.ReadValue("name", rule.m_sName);
			context.ReadValue("faction", rule.m_sFaction);
			if (rule.m_sFaction.IsEmpty())
				rule.m_sFaction = "*";

			ReadTexts(context, "vehicles", rule.m_aVehicles);
			ReadTexts(context, "roles", rule.m_aRoles);
			int limit;
			if (context.ReadValue("limit", limit))
				rule.m_iLimit = Math.Max(-1, limit);

			context.EndObject();

			string problem;
			if (rule.m_sId.IsEmpty())
				problem = "no id";
			else if (ids.Contains(rule.m_sId))
				problem = "id '" + rule.m_sId + "' is used twice";
			else if (rule.m_aVehicles.IsEmpty())
				problem = "no vehicles";

			if (!problem.IsEmpty())
			{
				QM_Log.Warn("Vehicles", "QM_Config_Invalid", string.Format("vehicles.json entry %1 skipped: %2", i + 1, problem));
				continue;
			}

			ids.Insert(rule.m_sId);
			m_aRules.Insert(rule);
		}

		context.EndArray();
		QM_Log.Info("Vehicles", "QM_Vehicles_Loaded", string.Format("%1 vehicle rules from %2", m_aRules.Count(), FilePath.StripPath(path)));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadTexts(JsonLoadContext context, string key, notnull array<string> target)
	{
		array<string> values = {};
		if (!context.ReadValue(key, values) || !values)
			return;

		foreach (string value : values)
		{
			value.TrimInPlace();
			if (!value.IsEmpty())
				target.Insert(value);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the prefab's GUID and path and those of its ancestors (read as QM_ItemDatabase.LineageOf does)
	protected array<string> LineageOf(ResourceName prefab)
	{
		array<string> lineage;
		if (m_mLineage.Find(prefab, lineage))
			return lineage;

		lineage = {prefab};
		Resource resource = Resource.Load(prefab);
		if (resource && resource.IsValid())
		{
			IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
			if (source)
				source = source.GetAncestor();

			while (source)
			{
				ResourceName ancestor = source.GetResourceName();
				if (!ancestor.IsEmpty() && !lineage.Contains(ancestor))
					lineage.Insert(ancestor);

				source = source.GetAncestor();
			}
		}

		m_mLineage.Set(prefab, lineage);
		return lineage;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if one of the rule's entries names the prefab or one of its ancestors
	bool Matches(notnull QM_VehicleRule rule, ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return false;

		array<string> lineage = LineageOf(prefab);
		foreach (string entry : rule.m_aVehicles)
		{
			bool byGuid = entry.StartsWith("{");
			string guid;
			if (byGuid)
				guid = QM_LoadoutApplier.ToGuid(entry);

			string needle = entry;
			needle.ToLower();
			foreach (string link : lineage)
			{
				if (byGuid)
				{
					if (QM_LoadoutApplier.ToGuid(link) == guid)
						return true;

					continue;
				}

				string path = link;
				path.ToLower();
				if (path.Contains(needle))
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return how many entities spawned under the rule for the faction still exist and are not destroyed
	int CountAlive(notnull QM_VehicleRule rule, string factionKey)
	{
		int alive;
		for (int i = m_aCounted.Count() - 1; i >= 0; i--)
		{
			QM_CountedVehicle counted = m_aCounted[i];
			SCR_DamageManagerComponent damage;
			if (counted.m_Entity)
				damage = SCR_DamageManagerComponent.GetDamageManager(counted.m_Entity);

			if (!counted.m_Entity || (damage && damage.IsDestroyed()))
			{
				m_aCounted.Remove(i);
				continue;
			}

			if (counted.m_sFaction == factionKey && Matches(rule, counted.m_sPrefab))
				alive++;
		}

		return alive;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: may a player of the faction with the QM role request the prefab?
	//! \param[out] key notice for the player (QM_Vehicle_RoleOnly or QM_Vehicle_Limit)
	//! \param[out] p1 the rule's name
	//! \param[out] p2 the limit, for QM_Vehicle_Limit
	bool MayRequest(ResourceName prefab, string factionKey, string roleId, out string key, out string p1, out string p2)
	{
		foreach (QM_VehicleRule rule : m_aRules)
		{
			if (!rule.AppliesToFaction(factionKey) || !Matches(rule, prefab))
				continue;

			if (!rule.m_aRoles.IsEmpty() && !rule.m_aRoles.Contains(roleId))
			{
				key = "QM_Vehicle_RoleOnly";
				p1 = rule.DisplayName();
				return false;
			}

			if (rule.m_iLimit >= 0 && CountAlive(rule, factionKey) >= rule.m_iLimit)
			{
				key = "QM_Vehicle_Limit";
				p1 = rule.DisplayName();
				p2 = rule.m_iLimit.ToString();
				return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player of the faction got this entity; from now on it counts for every rule that covers it
	void Register(notnull IEntity entity, ResourceName prefab, string factionKey)
	{
		foreach (QM_CountedVehicle known : m_aCounted)
		{
			if (known.m_Entity == entity)
				return;
		}

		QM_CountedVehicle counted = new QM_CountedVehicle();
		counted.m_Entity = entity;
		counted.m_sPrefab = prefab;
		counted.m_sFaction = factionKey;
		m_aCounted.Insert(counted);

		// The self-test counts in rules of its own, which are not stored
		if (this == s_Instance)
			QM_VehicleStore.OnChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: "Reload QM files" (QM_ConfigReload.GetOnReload); a broken file keeps the old rules
	static void OnReload(QM_ReloadReport report)
	{
		if (!FileIO.FileExists(FILE) && Get().m_aRules.IsEmpty())
			return;

		QM_VehicleRules loaded = new QM_VehicleRules();
		string name = FilePath.StripPath(FILE);
		if (FileIO.FileExists(FILE) && !loaded.Load(FILE))
		{
			report.m_aRefused.Insert(name);
			return;
		}

		loaded.m_aCounted = Get().m_aCounted;
		s_Instance = loaded;
		report.m_aLoaded.Insert(name);
	}
}
