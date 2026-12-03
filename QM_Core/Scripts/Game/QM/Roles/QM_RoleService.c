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
			string summary;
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

				ResourceName icon = ResolveIconPrefab(role, faction);
				table += string.Format("%1|%2|%3|%4|%5", faction.GetFactionKey(), role.m_sId, role.m_sName, prefab, icon);
				summary += string.Format(" %1=%2/%3", role.m_sId, FilePath.StripPath(prefab), FilePath.StripPath(icon));
				used++;
			}

			if (!summary.IsEmpty())
				QM_Log.Info("Roles", "QM_Roles_Faction", string.Format("%1:%2", faction.GetFactionKey(), summary));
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
	//! 2. the faction's vanilla loadout with the role's name, else with the first matching alias
	//!    (the default catalog uses vanilla role names),
	//! 3. the faction's first vanilla loadout (the rifleman in the vanilla loadout managers).
	static ResourceName ResolvePrefab(QM_Role role, Faction faction, SCR_LoadoutManager loadoutManager)
	{
		if (!role.m_sCharacterPrefab.IsEmpty())
			return role.m_sCharacterPrefab;

		ResourceName first;
		ResourceName byAlias;
		int bestAlias = int.MAX;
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

			string name = factionLoadout.GetLoadoutName();
			if (name == role.m_sName)
				return prefab;

			int aliasIndex = role.m_aAliases.Find(name);
			if (aliasIndex >= 0 && aliasIndex < bestAlias)
			{
				bestAlias = aliasIndex;
				byAlias = prefab;
			}

			if (first.IsEmpty())
				first = prefab;
		}

		if (!byAlias.IsEmpty())
			return byAlias;

		return first;
	}

	//------------------------------------------------------------------------------------------------
	//! Character whose deploy menu icon the role shows: the first character of the faction's entity catalog
	//! with the role's iconLabel (EEditableEntityLabel, for example ROLE_MEDIC). Empty: the spawn prefab's icon.
	//! The catalog exists in every game mode and in faction mods, unlike role loadouts (Conflict has none).
	static ResourceName ResolveIconPrefab(QM_Role role, Faction faction)
	{
		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		if (role.m_sIconLabel.IsEmpty() || !scrFaction)
			return ResourceName.Empty;

		int label = typename.StringToEnum(EEditableEntityLabel, role.m_sIconLabel);
		if (typename.EnumToString(EEditableEntityLabel, label) != role.m_sIconLabel)
		{
			QM_Log.Warn("Roles", "QM_Config_Invalid", string.Format("role %1: iconLabel '%2' is not an EEditableEntityLabel", role.m_sId, role.m_sIconLabel));
			return ResourceName.Empty;
		}

		SCR_EntityCatalog catalog = scrFaction.GetFactionEntityCatalogOfType(EEntityCatalogType.CHARACTER, false);
		if (!catalog)
			return ResourceName.Empty;

		array<SCR_EntityCatalogEntry> entries = {};
		if (catalog.GetEntityListWithLabel(label, entries) == 0)
			return ResourceName.Empty;

		return entries[0].GetPrefab();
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
	//! \return the player's QM role, or null for a vanilla loadout or a role removed from roles.json
	static QM_Role GetRole(int playerId)
	{
		string roleId = GetRoleId(playerId);
		if (roleId.IsEmpty())
			return null;

		return QM_RoleStore.Get().Find(roleId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player spawned from a QM role slot. Applies the base kit and the role's character labels.
	static void OnRoleSpawned(IEntity character, int playerId, string roleId)
	{
		if (!character)
			return;

		QM_Role role = QM_RoleStore.Get().Find(roleId);
		string report;
		bool applied = QM_BaseKit.Apply(character, role, playerId, report);
		QM_BaseKit.SetRoleLabels(character, role);

		if (applied)
			QM_Log.Info("Roles", "QM_Role_Spawned", string.Format("player %1 spawned as %2 (%3): %4", playerId, roleId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
		else
			QM_Log.Warn("Roles", "QM_Role_BaseKitFailed", string.Format("player %1 spawned as %2 (%3): %4", playerId, roleId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
	}
}
