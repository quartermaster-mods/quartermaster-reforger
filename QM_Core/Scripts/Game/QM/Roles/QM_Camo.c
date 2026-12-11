//! Uniform override (Ben, 11 December 2026): with camo.override on, a spawn of a faction with a chosen set comes as
//! the matching soldier of that set, with or without a QM role.
//! - Without a role: SCR_FactionPlayerLoadout.GetLoadoutResource (QM_FactionPlayerLoadout.c). The deploy menu sends
//!   that prefab with the spawn request (SCR_DeployMenuBase.c:444/775, SCR_AutoSpawnLogic.c:79) and the server spawns
//!   it as sent (SCR_SpawnHandlerComponent.c:230-252); the loadout gives the soldier its faction
//!   (SCR_PlayerFactionLoadout.c:21-29).
//! - QM roles: QM_RoleService.PublishRoles maps the role's soldier before it goes into the replicated slot table.
//! Server and clients read the replicated table (SCR_LoadoutManager.m_sQM_CamoTable) and the same catalogs, so the
//! deploy preview shows the soldier that spawns.
class QM_Camo
{
	//! "FACTION|prefab" -> mapped prefab
	protected static ref map<string, ResourceName> s_mCache;
	//! Faction key -> chosen set value; null: table not read yet
	protected static ref map<string, string> s_mSets;
	protected static bool s_bOverride;

	//------------------------------------------------------------------------------------------------
	//! Server: builds the table from quartermaster.json and replicates it (start, reload, setup page)
	static void Publish_S()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return;

		QM_Config config = QM_Config.Get();
		string table = "0";
		if (config.m_bCamoOverride)
			table = "1";

		foreach (string line : config.m_aCamoSets)
			table += "\n" + line;

		loadoutManager.QM_SetCamoTable_S(table);
	}

	//------------------------------------------------------------------------------------------------
	static void Invalidate()
	{
		s_mCache = null;
		s_mSets = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadTable()
	{
		if (s_mSets)
			return;

		s_mSets = new map<string, string>();
		s_mCache = new map<string, ResourceName>();
		s_bOverride = false;
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return;

		array<string> lines = {};
		loadoutManager.QM_GetCamoTable().Split("\n", lines, true);
		foreach (int i, string line : lines)
		{
			if (i == 0)
			{
				s_bOverride = line == "1";
				continue;
			}

			int separator = line.IndexOf("=");
			if (separator > 0)
				s_mSets.Set(line.Substring(0, separator), line.Substring(separator + 1, line.Length() - separator - 1));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return the faction's saved set (also while the override is off), else empty
	static string GetSet(string factionKey)
	{
		ReadTable();
		string value;
		s_mSets.Find(factionKey, value);
		return value;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsOverride()
	{
		ReadTable();
		return s_bOverride;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the soldier of the faction's chosen set that matches the prefab; the prefab itself if the override is
	//! off, the faction has no set or the set has no matching soldier
	static ResourceName Map(string factionKey, ResourceName prefab)
	{
		if (prefab.IsEmpty() || factionKey.IsEmpty())
			return prefab;

		ReadTable();
		string value;
		if (!s_bOverride || !s_mSets.Find(factionKey, value) || value.IsEmpty())
			return prefab;

		string key = factionKey + "|" + prefab;
		ResourceName mapped;
		if (s_mCache.Find(key, mapped))
			return mapped;

		mapped = MapWith(value, factionKey, prefab);
		s_mCache.Set(key, mapped);
		if (mapped == prefab)
			QM_Log.Info("Roles", "QM_Camo_Mapped", string.Format("%1: %2 kept, set '%3' has no matching soldier", factionKey, FilePath.StripPath(prefab), value));
		else
			QM_Log.Info("Roles", "QM_Camo_Mapped", string.Format("%1: %2 -> %3 (set '%4')", factionKey, FilePath.StripPath(prefab), FilePath.StripPath(mapped), value));

		return mapped;
	}

	//------------------------------------------------------------------------------------------------
	//! The soldier of the set (value as in camo.sets) that matches the prefab: same name parts
	//! (QM_SetupEditorAttributes.FindCounterpart), else the set's rifleman, else the prefab itself
	static ResourceName MapWith(string value, string factionKey, ResourceName prefab)
	{
		string sourceKey, folder;
		QM_SetupEditorAttributes.ParseSet(value, factionKey, sourceKey, folder);
		ResourceName soldier = QM_SetupEditorAttributes.FindCounterpart(sourceKey, folder, prefab);
		if (soldier.IsEmpty())
			soldier = QM_SetupEditorAttributes.FindSoldier(sourceKey, folder, "ROLE_RIFLEMAN");

		if (soldier.IsEmpty())
			return prefab;

		return soldier;
	}
}
