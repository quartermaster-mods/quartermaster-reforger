//! Server logic of roles (design: Roles, spawn and restart). Builds the role slot table from roles.json
//! and answers which role a player has. The player's role is the QM slot the loadout manager has assigned,
//! so it survives respawns and is reset by a server restart.
class QM_RoleService
{
	//! Delay of the base kit for the player who hosts the game (see OnRoleSpawned)
	static const int HOST_BASE_KIT_DELAY_MS = 1000;

	//! Locked role per identity ID (playerId as fallback); lives until the server restarts
	protected static ref map<string, string> s_mLockedRoles;

	//! Roles a Game Master gave, by LockKey: the player keeps exactly this role until the GM frees them again
	protected static ref map<string, string> s_mGrantedRoles;
	//! Factions whose roles are in the deploy menu table, in table order. They keep their place when the table is
	//! built again, so the slot numbers players already hold never move (see PublishRoles). Created on first use
	//! (no static initializer, CLAUDE.md rule 3).
	protected static ref array<string> s_aPublishedFactions;
	protected static bool s_bWatchingFactions;
	protected static bool s_bWatchingPlayerFactions;
	protected static bool s_bRepublishQueued;

	//! PickRoleForLoadout results
	static const int PICK_KEEP = 0;
	static const int PICK_ASSIGN = 1;
	static const int PICK_FULL = 2;
	static const int PICK_LOCKED = 3;

	//------------------------------------------------------------------------------------------------
	//! Server, at game start and whenever a faction becomes playable: fills the deploy menu slots from roles.json.
	//! A Game Master scenario may start with no playable faction and open them later (SCR_Faction.SetIsPlayable,
	//! SCR_Faction.c:445-459): such a faction's roles are appended then. Factions already in the table stay where they
	//! are, also when they stop being playable, so a player's slot number keeps naming the same role.
	static void PublishRoles()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!loadoutManager || !factionManager)
		{
			QM_Log.Warn("Roles", "QM_Roles_NoDeployMenu", "the world has no loadout manager or faction manager, QM roles are not offered");
			return;
		}

		// Before the roles: their soldiers follow the uniform table
		QM_Camo.Publish_S();

		// Only without roles (Ben, 11 December 2026): with roles on, the deploy menu previews the role's soldier
		QM_Config previewConfig = QM_Config.Get();
		loadoutManager.QM_SetPreviewBaseKit_S(!previewConfig.m_bRolesEnabled && previewConfig.m_bKitsWithoutRoles);

		array<Faction> listed = {};
		factionManager.GetFactionsList(listed);
		WatchFactions(listed);

		SCR_FactionManager scrFactionManager = SCR_FactionManager.Cast(factionManager);
		if (scrFactionManager && !s_bWatchingPlayerFactions)
		{
			s_bWatchingPlayerFactions = true;
			scrFactionManager.GetOnPlayerFactionChanged_S().Insert(OnPlayerFactionChanged_S);
		}

		if (!s_aPublishedFactions)
			s_aPublishedFactions = {};

		// Factions already in the table first, in their order, then the ones that are playable now
		array<Faction> factions = {};
		foreach (string key : s_aPublishedFactions)
		{
			Faction published = factionManager.GetFactionByKey(key);
			if (published)
				factions.Insert(published);
		}

		foreach (Faction candidate : listed)
		{
			if (!factions.Contains(candidate))
				factions.Insert(candidate);
		}

		// The catalog comes from the source in charge (sources.roles): roles.json or a registered provider
		// roles.enabled off: an empty table, so every faction shows its vanilla roles (QM_HasRolesForFaction)
		array<ref QM_Role> catalog = {};
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (provider && QM_Config.Get().m_bRolesEnabled)
			provider.GetRoles(catalog);
		else if (!QM_Config.Get().m_bRolesEnabled)
			QM_Log.Info("Roles", "QM_Roles_Off", "roles.enabled is off: no QM roles in the deploy menu, the scenario's own roles are used");

		string table;
		int used;
		int dropped;
		// Faction by faction, so a full pool cuts whole factions last and never leaves one half filled
		foreach (Faction faction : factions)
		{
			string summary;
			foreach (QM_Role role : catalog)
			{
				if (!role.m_bActive || !AppliesTo(role, faction, s_aPublishedFactions.Contains(faction.GetFactionKey())))
					continue;

				// camo.override: the matching soldier of the faction's chosen set (QM_Camo)
				ResourceName prefab = QM_Camo.Map(faction.GetFactionKey(), ResolvePrefab(role, faction, loadoutManager));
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
				ResourceName preview = ResolvePreviewPrefab(role, prefab, icon, faction.GetFactionKey());
				table += string.Format("%1|%2|%3|%4|%5|%6|%7|%8", faction.GetFactionKey(), role.m_sId, role.m_sName, prefab, icon, role.m_iLimit, preview, role.m_bGmOnly);
				summary += string.Format(" %1=%2/%3", role.m_sId, FilePath.StripPath(prefab), FilePath.StripPath(icon));
				used++;
			}

			if (!summary.IsEmpty())
			{
				QM_Log.Info("Roles", "QM_Roles_Faction", string.Format("%1:%2", faction.GetFactionKey(), summary));
				if (!s_aPublishedFactions.Contains(faction.GetFactionKey()))
					s_aPublishedFactions.Insert(faction.GetFactionKey());
			}
		}

		if (dropped > 0)
			QM_Log.Warn("Roles", "QM_Roles_PoolFull", string.Format("%1 role entries dropped: the deploy menu pool has %2 slots", dropped, SCR_LoadoutManager.QM_ROLE_SLOT_COUNT));

		loadoutManager.QM_SetRoleSlotTable_S(table);

		QM_Config config = QM_Config.Get();
		int scope = SCR_LoadoutManager.QM_LIMIT_NONE;
		if (config.m_sRoleLimitScope == "group")
			scope = SCR_LoadoutManager.QM_LIMIT_GROUP;
		else if (config.m_sRoleLimitScope == "faction")
			scope = SCR_LoadoutManager.QM_LIMIT_FACTION;

		int playerList = SCR_LoadoutManager.QM_PLAYER_LIST_FACTION;
		if (config.m_sUiPlayerListRoles == QM_Config.PLAYER_LIST_OFF)
			playerList = SCR_LoadoutManager.QM_PLAYER_LIST_OFF;
		else if (config.m_sUiPlayerListRoles == QM_Config.PLAYER_LIST_ALL)
			playerList = SCR_LoadoutManager.QM_PLAYER_LIST_ALL;

		loadoutManager.QM_SetRoleRules_S(scope, config.m_bRoleLockAfterFirstChoice, playerList, config.m_bDeployRoleOnMap);
		QM_Log.Info("Roles", "QM_Roles_Published", string.Format("%1 role slots in the deploy menu, limits per %2, role lock %3", used, config.m_sRoleLimitScope, config.m_bRoleLockAfterFirstChoice));

		// The roles of the locker loadouts can only be checked once the role catalog is known
		QM_LoadoutStore.Get().CheckRoles();
	}

	//------------------------------------------------------------------------------------------------
	//! A role with faction "*" applies to every playable faction, and to a faction already in the table
	protected static bool AppliesTo(QM_Role role, Faction faction, bool published)
	{
		if (role.m_sFaction != QM_RoleStore.ANY_FACTION)
			return role.m_sFaction == faction.GetFactionKey();

		if (published)
			return true;

		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		return scrFaction && scrFaction.IsPlayable();
	}

	//------------------------------------------------------------------------------------------------
	//! deploy.roleOnMap: a player who joins a faction gets its first free role right away, so the first deploy menu
	//! can continue without a role list (its Continue needs a loadout, SCR_RoleSelectionMenu.c:308). The real choice
	//! is made on the map, where vanilla lists the roles next to the spawn points. No role lock: that follows the
	//! first spawn. Hears SCR_FactionManager.GetOnPlayerFactionChanged_S (SCR_FactionManager.c:66, invoked :166).
	protected static void OnPlayerFactionChanged_S(int playerId, SCR_PlayerFactionAffiliationComponent component, Faction faction)
	{
		if (!faction || !QM_Config.Get().m_bDeployRoleOnMap)
			return;

		// Next frame: the faction is set everywhere first (as SCR_GroupsManagerComponent.c:1134)
		GetGame().GetCallqueue().CallLater(GiveFirstFreeRole_S, 0, false, playerId, faction.GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	protected static void GiveFirstFreeRole_S(int playerId, string factionKey)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!loadoutManager || !controller)
			return;

		// A role of this faction is enough, the player changes it on the map
		QM_RoleSlotLoadout current = QM_RoleSlotLoadout.Cast(loadoutManager.GetPlayerLoadout(playerId));
		if (current && current.GetFactionKey() == factionKey)
			return;

		QM_RoleSlotLoadout slot = loadoutManager.QM_FindFirstFreeSlot(factionKey, playerId);
		SCR_PlayerLoadoutComponent loadoutComponent = SCR_PlayerLoadoutComponent.Cast(controller.FindComponent(SCR_PlayerLoadoutComponent));
		if (!slot || !loadoutComponent)
		{
			QM_Log.Info("Roles", "QM_Role_OnMapNone", string.Format("player %1 joined %2: no free QM role to preselect, the first menu shows the roles", playerId, factionKey));
			return;
		}

		if (loadoutComponent.QM_AssignLoadout_S(loadoutManager.GetLoadoutIndex(slot)))
			QM_Log.Info("Roles", "QM_Role_OnMapPreselected", string.Format("player %1 joined %2: role %3 preselected, the role is picked on the map", playerId, factionKey, slot.QM_GetRoleId()));
	}

	//------------------------------------------------------------------------------------------------
	//! Once per game: hears when a faction becomes playable (SCR_Faction.GetOnFactionPlayableChanged, SCR_Faction.c:510)
	protected static void WatchFactions(notnull array<Faction> factions)
	{
		if (s_bWatchingFactions)
			return;

		s_bWatchingFactions = true;
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (scrFaction)
				scrFaction.GetOnFactionPlayableChanged().Insert(OnFactionPlayableChanged);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnFactionPlayableChanged(SCR_Faction faction, bool playable)
	{
		if (!playable || !faction || !Replication.IsServer() || IsFactionPublished(faction.GetFactionKey()))
			return;

		QM_Log.Info("Roles", "QM_Roles_FactionPlayable", string.Format("faction %1 became playable, its roles are added to the deploy menu", faction.GetFactionKey()));

		// A Game Master often opens several factions at once: build the table once, a frame later
		if (s_bRepublishQueued)
			return;

		s_bRepublishQueued = true;
		GetGame().GetCallqueue().CallLater(RepublishRoles, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the faction's roles are in the deploy menu table
	static bool IsFactionPublished(string factionKey)
	{
		return s_aPublishedFactions && s_aPublishedFactions.Contains(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	static int CountPublishedFactions()
	{
		if (!s_aPublishedFactions)
			return 0;

		return s_aPublishedFactions.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static void RepublishRoles()
	{
		s_bRepublishQueued = false;
		PublishRoles();
	}

	//------------------------------------------------------------------------------------------------
	//! Character prefab of a role slot, used for spawn, deploy menu icon and preview:
	//! 1. factionPrefabs or characterPrefab from roles.json,
	//! 2. the faction's vanilla loadout with the role's name, else with the first matching alias
	//!    (the default catalog uses vanilla role names),
	//! 3. the faction's first vanilla loadout (the rifleman in the vanilla loadout managers).
	static ResourceName ResolvePrefab(QM_Role role, Faction faction, SCR_LoadoutManager loadoutManager)
	{
		ResourceName own = role.GetCharacterPrefab(faction.GetFactionKey());
		if (!own.IsEmpty())
			return own;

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
	//! Character the deploy menu preview shows: the role's characterPrefab if roles.json sets one, else the icon
	//! character, else the spawn prefab. Without it every role previews its spawn prefab, and in Conflict all
	//! roles spawn the faction's player character (Campaign_US_Player.et), so every role showed the rifleman.
	static ResourceName ResolvePreviewPrefab(QM_Role role, ResourceName spawnPrefab, ResourceName iconPrefab, string factionKey = string.Empty)
	{
		if (role.GetCharacterPrefab(factionKey).IsEmpty() && !iconPrefab.IsEmpty())
			return iconPrefab;

		return spawnPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role ID of the player's deploy menu slot, or empty for a vanilla loadout
	static string GetRoleId(int playerId)
	{
		// roles.enabled off: nobody has a QM role, also a player who still sits in a slot from before the switch
		if (!QM_Config.Get().m_bRolesEnabled)
			return string.Empty;

		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return string.Empty;

		QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadoutManager.GetPlayerLoadout(playerId));
		if (slot)
			return slot.QM_GetRoleId();

		// Not from a QM slot: the source in charge may still know the role (QM_RoleProvider.GetPlayerRoleId)
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (provider)
			return provider.GetPlayerRoleId(playerId);

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the player's QM role, or null for a vanilla loadout or a role removed from roles.json
	static QM_Role GetRole(int playerId)
	{
		string roleId = GetRoleId(playerId);
		if (roleId.IsEmpty())
			return null;

		return FindRole(roleId);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role with this ID from the source in charge (sources.roles), or null
	static QM_Role FindRole(string roleId)
	{
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (!provider)
			return null;

		return provider.FindRole(roleId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player spawned from a QM role slot. Applies the base kit and the role's character labels.
	static void OnRoleSpawned(IEntity character, int playerId, string roleId)
	{
		if (!character)
			return;

		LockRole(playerId, roleId);

		// A player who hosts the game (listen server, Workbench) controls the character in the server's own
		// process: right after the spawn the weapon is still being drawn, and the weapon in hand cannot be deleted
		// ("could not delete Rifle_M16A2_M203"). Give the character a moment; on a dedicated server apply at once.
		PlayerController localController = GetGame().GetPlayerController();
		if (localController && localController.GetPlayerId() == playerId)
		{
			GetGame().GetCallqueue().CallLater(ApplyBaseKit, HOST_BASE_KIT_DELAY_MS, false, character, playerId, roleId);
			return;
		}

		ApplyBaseKit(character, playerId, roleId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyBaseKit(IEntity character, int playerId, string roleId)
	{
		if (!character)
			return;

		QM_Role role = FindRole(roleId);
		string report;
		bool applied = QM_BaseKit.Apply(character, role, playerId, report);
		QM_BaseKit.SetRoleLabels(character, role);

		QM_Api.GetOnRoleSpawned().Invoke(playerId, roleId);
		QM_Api.GetOnBaseKitApplied().Invoke(playerId, roleId, applied);

		if (applied)
			QM_Log.Info("Roles", "QM_Role_Spawned", string.Format("player %1 spawned as %2 (%3): %4", playerId, roleId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
		else
			QM_Log.Warn("Roles", "QM_Role_BaseKitFailed", string.Format("player %1 spawned as %2 (%3): %4", playerId, roleId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
	}

	//------------------------------------------------------------------------------------------------
	//! Server, locker.takeAssignsRole: which role taking this loadout gives the player.
	//! PICK_KEEP: open loadout, the player already has one of its roles, or the faction offers none of them.
	//! PICK_ASSIGN: outSlot is the first role of the list the player may take (limit and role lock as in the
	//! deploy menu, QM_CanTakeRole). PICK_LOCKED or PICK_FULL: none may be taken, outReason says why (for the log).
	static int PickRoleForLoadout(int playerId, string factionKey, notnull QM_Loadout loadout, out QM_RoleSlotLoadout outSlot, out string outReason, bool logNotOffered = false)
	{
		if (loadout.IsOpen() || loadout.IsForRole(GetRoleId(playerId)))
			return PICK_KEEP;

		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return PICK_KEEP;

		string locked = loadoutManager.QM_GetLockedRole(playerId);
		int result = PICK_KEEP;
		foreach (string roleId : loadout.m_aRoles)
		{
			QM_RoleSlotLoadout slot = loadoutManager.QM_FindRoleSlot(factionKey, roleId);
			if (!slot)
				continue;

			string reason;
			if (loadoutManager.QM_CanTakeRole(slot, playerId, reason))
			{
				outSlot = slot;
				return PICK_ASSIGN;
			}

			outReason = string.Format("%1: %2", roleId, reason);
			if (!locked.IsEmpty() && locked != roleId)
				result = PICK_LOCKED;
			else if (result != PICK_LOCKED)
				result = PICK_FULL;
		}

		if (result == PICK_KEEP && logNotOffered)
			QM_Log.Warn("Locker", "QM_Locker_RoleNotOffered", string.Format("loadout %1: faction %2 offers none of its roles, the player keeps the current role", loadout.m_sId, factionKey));

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: gives the player a role slot without a respawn (locker.takeAssignsRole). The deploy menu selection,
	//! the role counts, role lock, character labels and the item and spawn rules follow; the base kit does not,
	//! the locker loadout replaces it. The next respawn uses the new role.
	static bool AssignRole_S(int playerId, IEntity character, notnull QM_RoleSlotLoadout slot, int gmPlayerId = 0)
	{
		string roleId = slot.QM_GetRoleId();
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
		SCR_PlayerLoadoutComponent loadoutComponent;
		if (controller)
			loadoutComponent = SCR_PlayerLoadoutComponent.Cast(controller.FindComponent(SCR_PlayerLoadoutComponent));

		if (!loadoutManager || !loadoutComponent || !loadoutComponent.QM_AssignLoadout_S(loadoutManager.GetLoadoutIndex(slot)))
		{
			QM_Log.Warn("Roles", "QM_Role_AssignFailed", string.Format("player %1 could not be given role %2 (%3)", playerId, roleId, slot.GetFactionKey()));
			return false;
		}

		QM_Role role = FindRole(roleId);
		LockRole(playerId, roleId);
		if (character)
			QM_BaseKit.SetRoleLabels(character, role);

		QM_SpawnService.Publish(playerId);
		QM_Api.GetOnRoleChanged().Invoke(playerId, roleId);
		if (gmPlayerId > 0)
			QM_Log.Info("Roles", "QM_Role_Assigned", string.Format("Game Master %1 gave player %2 the role %3 (%4)", gmPlayerId, playerId, roleId, slot.GetFactionKey()));
		else
			QM_Log.Info("Roles", "QM_Role_Assigned", string.Format("player %1 took a locker loadout and is now %2 (%3)", playerId, roleId, slot.GetFactionKey()));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Identity ID, the same after a reconnect. A dedicated server without backend connection (local dev server)
	//! has none (SCR_PlayerIdentityUtils.c:20 only covers the Peer Tool), so the player name stands in, like
	//! the vanilla Peer Tool fallback; the player ID would change with every reconnect.
	static string LockKey(int playerId)
	{
		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (!identity.IsEmpty() && identity != UUID.NULL_UUID)
			return identity;

		return "name:" + GetGame().GetPlayerManager().GetPlayerName(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: locks the player to the role at the first spawn, if roles.lockAfterFirstChoice is on
	protected static void LockRole(int playerId, string roleId)
	{
		if (!QM_Config.Get().m_bRoleLockAfterFirstChoice || roleId.IsEmpty())
			return;

		if (!s_mLockedRoles)
			s_mLockedRoles = new map<string, string>();

		string key = LockKey(playerId);
		if (s_mLockedRoles.Contains(key))
			return;

		s_mLockedRoles.Set(key, roleId);
		QM_Log.Info("Roles", "QM_Role_Locked", string.Format("player %1 (%2) is locked to %3 until the server restarts", playerId, key, roleId));
		PublishLocks();
		QM_Api.GetOnRoleLocked().Invoke(playerId, roleId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the Game Master gives the player a role (GM attribute "QM role"). The player keeps it, also a
	//! gmOnly role, until the GM frees them; a role lock moves to it. Limits still apply.
	static bool GrantRole_S(int playerId, notnull QM_RoleSlotLoadout slot, int gmPlayerId)
	{
		if (!s_mGrantedRoles)
			s_mGrantedRoles = new map<string, string>();

		string key = LockKey(playerId);
		string roleId = slot.QM_GetRoleId();
		string before;
		s_mGrantedRoles.Find(key, before);

		// Before the assignment, so the deploy menu check (CanAssignLoadout_S) lets a gmOnly role through
		s_mGrantedRoles.Set(key, roleId);
		if (s_mLockedRoles)
			s_mLockedRoles.Remove(key);

		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!AssignRole_S(playerId, character, slot, gmPlayerId))
		{
			if (before.IsEmpty())
				s_mGrantedRoles.Remove(key);
			else
				s_mGrantedRoles.Set(key, before);

			PublishLocks();
			return false;
		}

		PublishLocks();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: frees the player from a GM role and from the role lock; the next respawn may use any role
	static void ReleaseRole_S(int playerId, int gmPlayerId)
	{
		string key = LockKey(playerId);
		bool changed;
		if (s_mGrantedRoles && s_mGrantedRoles.Contains(key))
		{
			s_mGrantedRoles.Remove(key);
			changed = true;
		}

		if (s_mLockedRoles && s_mLockedRoles.Contains(key))
		{
			s_mLockedRoles.Remove(key);
			changed = true;
		}

		if (!changed)
			return;

		QM_Log.Info("Roles", "QM_Role_Released", string.Format("Game Master %1 freed player %2 (%3) from the role lock", gmPlayerId, playerId, key));
		PublishLocks();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: \return the role a Game Master gave the player, or empty
	static string GetGrantedRoleId(int playerId)
	{
		if (!s_mGrantedRoles)
			return string.Empty;

		string roleId;
		s_mGrantedRoles.Find(LockKey(playerId), roleId);
		return roleId;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: \return the role the player is locked to (a role from the Game Master first), or empty
	static string GetLockedRoleId(int playerId)
	{
		string granted = GetGrantedRoleId(playerId);
		if (!granted.IsEmpty())
			return granted;

		if (!s_mLockedRoles)
			return string.Empty;

		string roleId;
		s_mLockedRoles.Find(LockKey(playerId), roleId);
		return roleId;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: replicates the locks of the connected players (after a lock, a login or a logout)
	static void PublishLocks()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return;

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		string locks;
		string grants;
		foreach (int playerId : players)
		{
			string roleId = GetLockedRoleId(playerId);
			if (!roleId.IsEmpty())
			{
				if (!locks.IsEmpty())
					locks += "\n";

				locks += string.Format("%1|%2", playerId, roleId);
			}

			string granted = GetGrantedRoleId(playerId);
			if (!granted.IsEmpty())
			{
				if (!grants.IsEmpty())
					grants += "\n";

				grants += string.Format("%1|%2", playerId, granted);
			}
		}

		loadoutManager.QM_SetRoleLocks_S(locks, grants);
	}
}
