//! Server logic of roles (design: Roles, spawn and restart). Builds the role slot table from roles.json
//! and answers which role a player has. The player's role is the QM slot the loadout manager has assigned,
//! so it survives respawns and is reset by a server restart.
class QM_RoleService
{
	//------------------------------------------------------------------------------------------------
	//! Server, at game start: fills the deploy menu slots from roles.json
	static void PublishRoles()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!loadoutManager || !factionManager)
		{
			QM_Log.Warn("Roles", "QM_Roles_NoDeployMenu", "the world has no loadout manager or faction manager, QM roles are not offered");
			return;
		}

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);

		string table;
		int used;
		int dropped;
		// Faction by faction, so a full pool cuts whole factions last and never leaves one half filled
		foreach (Faction faction : factions)
		{
			foreach (QM_Role role : QM_RoleStore.Get().GetRoles())
			{
				if (!role.m_bActive || !AppliesTo(role, faction))
					continue;

				ResourceName prefab = ResolvePrefab(role, faction, loadoutManager);
				if (prefab.IsEmpty())
				{
					QM_Log.Warn("Roles", "QM_Roles_NoPrefab", string.Format("role %1 skipped for faction %2: no characterPrefab and no vanilla loadout of that faction", role.m_sId, faction.GetFactionKey()));
					continue;
				}

				if (used >= SCR_LoadoutManager.QM_ROLE_SLOT_COUNT)
				{
					dropped++;
					continue;
				}

				if (used > 0)
					table += "\n";

				table += string.Format("%1|%2|%3|%4", faction.GetFactionKey(), role.m_sId, role.m_sName, prefab);
				used++;
			}
		}

		if (dropped > 0)
			QM_Log.Warn("Roles", "QM_Roles_PoolFull", string.Format("%1 role entries dropped: the deploy menu pool has %2 slots", dropped, SCR_LoadoutManager.QM_ROLE_SLOT_COUNT));

		loadoutManager.QM_SetRoleSlotTable_S(table);
		QM_Log.Info("Roles", "QM_Roles_Published", string.Format("%1 role slots in the deploy menu", used));
	}

	//------------------------------------------------------------------------------------------------
	//! A role with faction "*" applies to every playable faction
	protected static bool AppliesTo(QM_Role role, Faction faction)
	{
		if (role.m_sFaction != QM_RoleStore.ANY_FACTION)
			return role.m_sFaction == faction.GetFactionKey();

		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		return scrFaction && scrFaction.IsPlayable();
	}

	//------------------------------------------------------------------------------------------------
	//! Character prefab of a role slot, used for spawn, deploy menu icon and preview:
	//! 1. characterPrefab from roles.json,
	//! 2. the faction's vanilla loadout with the same name (the default catalog uses the vanilla role names),
	//! 3. the faction's first vanilla loadout (the rifleman in the vanilla loadout managers).
	static ResourceName ResolvePrefab(QM_Role role, Faction faction, SCR_LoadoutManager loadoutManager)
	{
		if (!role.m_sCharacterPrefab.IsEmpty())
			return role.m_sCharacterPrefab;

		ResourceName first;
		string factionKey = faction.GetFactionKey();
		foreach (SCR_BasePlayerLoadout loadout : loadoutManager.GetPlayerLoadouts())
		{
			// Only plain vanilla faction loadouts: no QM slots, no arsenal loadouts
			SCR_FactionPlayerLoadout factionLoadout = SCR_FactionPlayerLoadout.Cast(loadout);
			if (!factionLoadout || QM_RoleSlotLoadout.Cast(loadout) || SCR_PlayerArsenalLoadout.Cast(loadout))
				continue;

			if (factionLoadout.GetFactionKey() != factionKey)
				continue;

			ResourceName prefab = factionLoadout.GetDefaultLoadoutResource();
			if (prefab.IsEmpty())
				continue;

			if (factionLoadout.GetLoadoutName() == role.m_sName)
				return prefab;

			if (first.IsEmpty())
				first = prefab;
		}

		return first;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role ID of the player's deploy menu slot, or empty for a vanilla loadout
	static string GetRoleId(int playerId)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return string.Empty;

		QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadoutManager.GetPlayerLoadout(playerId));
		if (!slot)
			return string.Empty;

		return slot.QM_GetRoleId();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player spawned from a QM role slot. The base kit follows in the next M3 step.
	static void OnRoleSpawned(IEntity character, int playerId, string roleId)
	{
		QM_Log.Info("Roles", "QM_Role_Spawned", string.Format("player %1 spawned as %2 (%3)", playerId, roleId, SCR_ResourceNameUtils.GetPrefabName(character)));
	}
}
