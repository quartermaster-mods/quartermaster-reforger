//! Deploy menu hook (design: Roles, spawn and restart, deploy menu integration).
//! SCR_LoadoutManager replicates a player's choice only as an index into m_aPlayerLoadouts
//! (SCR_LoadoutManager.c:205-206, SCR_PlayerLoadoutComponent.c:232/247). QM therefore appends a fixed pool of
//! QM_RoleSlotLoadout entries behind the vanilla loadouts, on every machine in the same order, and never adds,
//! removes or reorders them at runtime. Only the role slot table replicates: one line per slot,
//! "faction|roleId|name|prefab|iconPrefab", an empty line for an unused slot.
modded class SCR_LoadoutManager
{
	//! Size of the role pool; more active roles than this are dropped with a warning (QM_RoleService)
	static const int QM_ROLE_SLOT_COUNT = 64;

	protected ref array<QM_RoleSlotLoadout> m_aQM_RoleSlots;

	[RplProp(onRplName: "QM_OnRoleSlotTableChanged")]
	protected string m_sQM_RoleSlotTable;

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

			if (fields.Count() == 5 && !fields[1].IsEmpty())
				slot.QM_Apply(fields[0], fields[1], fields[2], fields[3], fields[4]);
			else
				slot.QM_Clear();
		}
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
			return slot.QM_IsActive();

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
