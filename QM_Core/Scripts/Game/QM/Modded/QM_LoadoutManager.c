//! Deploy menu hook (design: Roles, spawn and restart, deploy menu integration).
//! SCR_LoadoutManager replicates a player's choice only as an index into m_aPlayerLoadouts
//! (SCR_LoadoutManager.c:205-206, SCR_PlayerLoadoutComponent.c:232/247). QM therefore appends a fixed pool of
//! QM_RoleSlotLoadout entries behind the vanilla loadouts, on every machine in the same order, and never adds,
//! removes or reorders them at runtime. Only the role slot table replicates: one line per slot,
//! "faction|roleId|name|prefab|iconPrefab|limit", an empty line for an unused slot.
//! Role limits and the role lock are checked here on both sides: vanilla replicates every player's chosen
//! loadout to all machines (m_aPlayerLoadoutInfo, SCR_LoadoutManager.c:14), so a client can count roles itself.
modded class SCR_LoadoutManager
{
	//! Size of the role pool; more active roles than this are dropped with a warning (QM_RoleService)
	static const int QM_ROLE_SLOT_COUNT = 64;

	protected ref array<QM_RoleSlotLoadout> m_aQM_RoleSlots;

	[RplProp(onRplName: "QM_OnRoleSlotTableChanged")]
	protected string m_sQM_RoleSlotTable;

	//! 0 none, 1 group, 2 faction (roles.limitScope)
	[RplProp()]
	protected int m_iQM_LimitScope;

	//! roles.lockAfterFirstChoice
	[RplProp()]
	protected bool m_bQM_RoleLock;

	//! ui.playerListRoles: QM_PLAYER_LIST_OFF, _FACTION or _ALL
	[RplProp()]
	protected int m_iQM_PlayerListRoles = QM_PLAYER_LIST_FACTION;

	//! deploy.roleOnMap: the first deploy menu hides the role list
	[RplProp()]
	protected bool m_bQM_RoleOnMap;

	//! Uniform override (QM_Camo): first line "1" or "0" (camo.override), then one "FACTION=value" per chosen set.
	//! The sets travel also while the override is off: the setup page lists the sets of the saved faction.
	//! Roles off and kits.withoutRoles on: the deploy menu previews a scenario loadout with the base kit
	//! (QM_LoadoutPreview.c)
	[RplProp()]
	protected bool m_bQM_PreviewBaseKit;

	[RplProp(onRplName: "QM_OnCamoTableChanged")]
	protected string m_sQM_CamoTable;

	static const int QM_PLAYER_LIST_OFF = 0;
	static const int QM_PLAYER_LIST_FACTION = 1;
	static const int QM_PLAYER_LIST_ALL = 2;

	//! Locked roles of connected players, one "playerId|roleId" per line
	[RplProp(onRplName: "QM_OnRoleLocksChanged")]
	protected string m_sQM_RoleLocks;

	protected ref map<int, string> m_mQM_RoleLocks;

	//! Roles a Game Master gave, one "playerId|roleId" per line (QM_RoleService.GrantRole_S)
	[RplProp(onRplName: "QM_OnRoleLocksChanged")]
	protected string m_sQM_RoleGrants;

	protected ref map<int, string> m_mQM_RoleGrants;

	static const int QM_LIMIT_NONE = 0;
	static const int QM_LIMIT_GROUP = 1;
	static const int QM_LIMIT_FACTION = 2;

	//------------------------------------------------------------------------------------------------
	//! Appends the pool once, before the first index is used
	protected void QM_EnsureRoleSlots()
	{
		if (m_aQM_RoleSlots)
			return;

		m_aQM_RoleSlots = {};
		if (!m_aPlayerLoadouts)
			m_aPlayerLoadouts = {};

		for (int i = 0; i < QM_ROLE_SLOT_COUNT; i++)
		{
			QM_RoleSlotLoadout slot = new QM_RoleSlotLoadout();
			slot.QM_Clear();
			m_aPlayerLoadouts.Insert(slot);
			m_aQM_RoleSlots.Insert(slot);
		}

		QM_ApplyRoleSlotTable();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets the role slot table and replicates it
	void QM_SetRoleSlotTable_S(string table)
	{
		m_sQM_RoleSlotTable = table;
		QM_EnsureRoleSlots();
		QM_ApplyRoleSlotTable();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets the uniform table and replicates it
	void QM_SetCamoTable_S(string table)
	{
		if (table == m_sQM_CamoTable)
			return;

		m_sQM_CamoTable = table;
		QM_Camo.Invalidate();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: whether spawns without a role get the base kit (preview on every machine)
	void QM_SetPreviewBaseKit_S(bool baseKit)
	{
		if (baseKit == m_bQM_PreviewBaseKit)
			return;

		m_bQM_PreviewBaseKit = baseKit;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	bool QM_IsPreviewBaseKit()
	{
		return m_bQM_PreviewBaseKit;
	}

	//------------------------------------------------------------------------------------------------
	string QM_GetCamoTable()
	{
		return m_sQM_CamoTable;
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnCamoTableChanged()
	{
		QM_Camo.Invalidate();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnRoleSlotTableChanged()
	{
		QM_EnsureRoleSlots();
		QM_ApplyRoleSlotTable();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_ApplyRoleSlotTable()
	{
		array<string> lines = {};
		m_sQM_RoleSlotTable.Split("\n", lines, false);

		foreach (int i, QM_RoleSlotLoadout slot : m_aQM_RoleSlots)
		{
			array<string> fields = {};
			if (i < lines.Count())
				lines[i].Split("|", fields, false);

			if (fields.Count() >= 7 && !fields[1].IsEmpty())
				slot.QM_Apply(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5].ToInt(), fields[6], fields.Count() > 7 && fields[7] == "1");
			else
				slot.QM_Clear();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets limit scope and role lock from quartermaster.json and replicates them
	void QM_SetRoleRules_S(int limitScope, bool roleLock, int playerListRoles, bool roleOnMap = false)
	{
		m_iQM_LimitScope = limitScope;
		m_bQM_RoleLock = roleLock;
		m_iQM_PlayerListRoles = playerListRoles;
		m_bQM_RoleOnMap = roleOnMap;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Client and server: deploy.roleOnMap
	bool QM_IsRoleOnMap()
	{
		return m_bQM_RoleOnMap;
	}

	//------------------------------------------------------------------------------------------------
	//! Server, deploy.roleOnMap: the first slot of the faction the player may take, or null
	QM_RoleSlotLoadout QM_FindFirstFreeSlot(string factionKey, int playerId)
	{
		QM_EnsureRoleSlots();
		foreach (QM_RoleSlotLoadout slot : m_aQM_RoleSlots)
		{
			string reason;
			if (slot.QM_IsActive() && slot.GetFactionKey() == factionKey && QM_CanTakeRole(slot, playerId, reason))
				return slot;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Client and server: who sees role icons in the player list (ui.playerListRoles)
	int QM_GetPlayerListRoles()
	{
		return m_iQM_PlayerListRoles;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets the locked roles of the connected players and replicates them
	void QM_SetRoleLocks_S(string locks, string grants)
	{
		if (locks == m_sQM_RoleLocks && grants == m_sQM_RoleGrants)
			return;

		m_sQM_RoleLocks = locks;
		m_sQM_RoleGrants = grants;
		QM_ParseRoleLocks();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnRoleLocksChanged()
	{
		QM_ParseRoleLocks();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_ParseRoleLocks()
	{
		m_mQM_RoleLocks = QM_ParsePlayerRoles(m_sQM_RoleLocks);
		m_mQM_RoleGrants = QM_ParsePlayerRoles(m_sQM_RoleGrants);
	}

	//------------------------------------------------------------------------------------------------
	protected static map<int, string> QM_ParsePlayerRoles(string text)
	{
		map<int, string> result = new map<int, string>();
		array<string> lines = {};
		text.Split("\n", lines, true);
		foreach (string line : lines)
		{
			array<string> fields = {};
			line.Split("|", fields, false);
			if (fields.Count() == 2)
				result.Set(fields[0].ToInt(), fields[1]);
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role a Game Master gave the player, or empty
	string QM_GetGrantedRole(int playerId)
	{
		if (Replication.IsServer())
			return QM_RoleService.GetGrantedRoleId(playerId);

		if (!m_mQM_RoleGrants)
			return string.Empty;

		string roleId;
		m_mQM_RoleGrants.Find(playerId, roleId);
		return roleId;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role the player is locked to, or empty
	string QM_GetLockedRole(int playerId)
	{
		// A role from the Game Master binds like a lock, also without roles.lockAfterFirstChoice
		string granted = QM_GetGrantedRole(playerId);
		if (!granted.IsEmpty())
			return granted;

		if (!m_bQM_RoleLock)
			return string.Empty;

		// The server asks the role service directly: the replicated table may lag behind a reconnect
		if (Replication.IsServer())
			return QM_RoleService.GetLockedRoleId(playerId);

		if (!m_mQM_RoleLocks)
			return string.Empty;

		string roleId;
		m_mQM_RoleLocks.Find(playerId, roleId);
		return roleId;
	}

	//------------------------------------------------------------------------------------------------
	bool QM_IsLimitActive()
	{
		return m_iQM_LimitScope != QM_LIMIT_NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Role lock and role limit for one player (server and client).
	//! \param[out] reason why not, for the log
	bool QM_CanTakeRole(notnull QM_RoleSlotLoadout slot, int playerId, out string reason)
	{
		string factionKey = slot.GetFactionKey();
		string roleId = slot.QM_GetRoleId();

		// gmOnly: hidden in the deploy menu unless the Game Master gave the player this role
		if (slot.QM_IsGmOnly() && QM_GetGrantedRole(playerId) != roleId)
		{
			reason = "given by the Game Master only";
			return false;
		}

		// Role lock: only the locked role, as long as the player's faction offers it
		string locked = QM_GetLockedRole(playerId);
		if (!locked.IsEmpty() && locked != roleId && QM_FactionOffersRole(factionKey, locked))
		{
			reason = "locked to " + locked;
			return false;
		}

		int limit = slot.QM_GetLimit();
		if (m_iQM_LimitScope == QM_LIMIT_NONE || limit <= 0)
			return true;

		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		SCR_AIGroup group;
		if (m_iQM_LimitScope == QM_LIMIT_GROUP)
		{
			// Without a group the group limit does not apply
			if (!groupsManager)
				return true;

			group = groupsManager.GetPlayerGroup(playerId);
			if (!group)
				return true;
		}

		// Other connected players holding this role (chosen counts, spawned or not)
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		int taken;
		foreach (int otherId : players)
		{
			if (otherId == playerId)
				continue;

			QM_RoleSlotLoadout other = QM_RoleSlotLoadout.Cast(GetPlayerLoadout(otherId));
			if (!other || other.QM_GetRoleId() != roleId || other.GetFactionKey() != factionKey)
				continue;

			if (group && groupsManager.GetPlayerGroup(otherId) != group)
				continue;

			taken++;
		}

		if (taken < limit)
			return true;

		reason = string.Format("%1 of %2 taken", taken, limit);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool QM_FactionOffersRole(string factionKey, string roleId)
	{
		return QM_FindRoleSlot(factionKey, roleId) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the active slot of this role for this faction, or null if the faction does not offer the role
	QM_RoleSlotLoadout QM_FindRoleSlot(string factionKey, string roleId)
	{
		QM_EnsureRoleSlots();
		foreach (QM_RoleSlotLoadout slot : m_aQM_RoleSlots)
		{
			if (slot.QM_IsActive() && slot.GetFactionKey() == factionKey && slot.QM_GetRoleId() == roleId)
				return slot;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Every role in the role slot table, each once, in table order, with its display name. The table replicates,
	//! so server and clients get the same list (the locker roles attribute relies on that order).
	int QM_GetRoleChoices(notnull array<string> outIds, notnull array<string> outNames)
	{
		outIds.Clear();
		outNames.Clear();
		QM_EnsureRoleSlots();
		foreach (QM_RoleSlotLoadout slot : m_aQM_RoleSlots)
		{
			if (!slot.QM_IsActive() || outIds.Contains(slot.QM_GetRoleId()))
				continue;

			outIds.Insert(slot.QM_GetRoleId());
			outNames.Insert(slot.GetLoadoutName());
		}

		return outIds.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! \return the QM role slot, or null for a vanilla loadout
	QM_RoleSlotLoadout QM_GetRoleSlot(SCR_BasePlayerLoadout loadout)
	{
		return QM_RoleSlotLoadout.Cast(loadout);
	}

	//------------------------------------------------------------------------------------------------
	//! true if QM offers at least one role for the faction; then the vanilla loadouts of that faction are hidden
	bool QM_HasRolesForFaction(Faction faction)
	{
		if (!faction)
			return false;

		QM_EnsureRoleSlots();
		string factionKey = faction.GetFactionKey();
		foreach (QM_RoleSlotLoadout slot : m_aQM_RoleSlots)
		{
			if (slot.QM_IsActive() && slot.GetFactionKey() == factionKey)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps only the active QM slots if the faction has QM roles; vanilla lists stay untouched otherwise
	protected int QM_FilterForFaction(Faction faction, notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		if (!QM_HasRolesForFaction(faction))
			return loadouts.Count();

		for (int i = loadouts.Count() - 1; i >= 0; i--)
		{
			QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadouts[i]);
			if (!slot || !slot.QM_IsActive())
				loadouts.RemoveOrdered(i);
		}

		return loadouts.Count();
	}

	//------------------------------------------------------------------------------------------------
	override int GetPlayerLoadoutsByFaction(Faction faction, out notnull array<ref SCR_BasePlayerLoadout> outLoadouts)
	{
		QM_EnsureRoleSlots();
		super.GetPlayerLoadoutsByFaction(faction, outLoadouts);
		return QM_FilterForFaction(faction, outLoadouts);
	}

	//------------------------------------------------------------------------------------------------
	//! The deploy menu calls this instead of GetPlayerLoadoutsByFaction when the player is in a group and the
	//! faction has group roles (SCR_LoadoutRequestUIComponent.c:272-279), as in Conflict. Vanilla keeps only
	//! loadouts listed in the group's roles, which never contain QM slots, so QM returns its faction list.
	override int GetPlayerLoadoutsByGroup(notnull SCR_AIGroup group, notnull Faction faction, out notnull array<ref SCR_BasePlayerLoadout> outLoadouts)
	{
		if (!QM_HasRolesForFaction(faction))
			return super.GetPlayerLoadoutsByGroup(group, faction, outLoadouts);

		return GetPlayerLoadoutsByFaction(faction, outLoadouts);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanAssignLoadout_S(SCR_PlayerLoadoutComponent playerLoadoutComponent, SCR_BasePlayerLoadout loadout)
	{
		if (!super.CanAssignLoadout_S(playerLoadoutComponent, loadout))
			return false;

		QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
		if (slot)
		{
			if (!slot.QM_IsActive())
				return false;

			int playerId = playerLoadoutComponent.GetPlayerId();
			string reason;
			if (QM_CanTakeRole(slot, playerId, reason))
				return true;

			QM_Log.Info("Roles", "QM_Role_Refused", string.Format("player %1 may not take %2 (%3): %4", playerId, slot.QM_GetRoleId(), slot.GetFactionKey(), reason));
			return false;
		}

		// A vanilla loadout is refused while QM offers roles for the player's faction
		SCR_FactionPlayerLoadout factionLoadout = SCR_FactionPlayerLoadout.Cast(loadout);
		if (factionLoadout && GetGame().GetFactionManager())
			return !QM_HasRolesForFaction(GetGame().GetFactionManager().GetFactionByKey(factionLoadout.GetFactionKey()));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override array<ref SCR_BasePlayerLoadout> GetPlayerLoadouts()
	{
		QM_EnsureRoleSlots();
		return super.GetPlayerLoadouts();
	}

	//------------------------------------------------------------------------------------------------
	override int GetPlayerLoadouts(out notnull array<SCR_BasePlayerLoadout> outLoadouts)
	{
		QM_EnsureRoleSlots();
		return super.GetPlayerLoadouts(outLoadouts);
	}

	//------------------------------------------------------------------------------------------------
	override int GetLoadoutCount()
	{
		QM_EnsureRoleSlots();
		return super.GetLoadoutCount();
	}

	//------------------------------------------------------------------------------------------------
	override int GetLoadoutIndex(SCR_BasePlayerLoadout loadout)
	{
		QM_EnsureRoleSlots();
		return super.GetLoadoutIndex(loadout);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BasePlayerLoadout GetLoadoutByIndex(int index)
	{
		QM_EnsureRoleSlots();
		return super.GetLoadoutByIndex(index);
	}
}
