//! Game Master attribute "QM role" on a player's character (design: Roles, GM-only roles; the GM can lift a role
//! lock). "Free choice" (index 0): no role from the GM and no role lock, the player picks at the next respawn.
//! A role: the player gets it now, as with locker.takeAssignsRole (deploy menu selection, labels, item and
//! spawn rules; the gear stays), and keeps it until the GM frees them, also a gmOnly role (roles.json).
//! Server attribute; gm.rights "changeRole". The buttons list every role of the role slot table, the same list
//! on server and clients; a role the player's faction does not offer is refused with a log line.
//! It is appended through the list in QM_LockerEditorAttributes.CONFIG.
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_PlayerRoleEditorAttribute : SCR_BasePresetsEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create("#QM_Role_AttrName", "#QM_Role_AttrDescription");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_LockerEditorAttributes.CATEGORY_ENTITY;

		if (m_Layout.IsEmpty())
			m_Layout = QM_LockerEditorAttributes.LAYOUT_SELECTION;

		m_iButtonsOnRow = 3;
		m_bUseIcon = false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the player ID of a player-controlled character, else 0
	protected static int GetPlayerId(Managed item)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(item);
		if (!editable || !editable.GetOwner())
			return 0;

		return GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(editable.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool MayChange()
	{
		if (!QM_Authority.IsAuthority())
			return true;

		return QM_Config.Get().HasGmRight(QM_Config.GM_CHANGE_ROLE);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		int playerId = GetPlayerId(item);
		if (playerId <= 0 || !MayChange())
			return null;

		array<string> ids = {};
		array<string> names = {};
		if (QM_LockerEditorAttributes.GetRoleChoices(ids, names) == 0)
			return null;

		// The role the player is held to: from the GM, else the role lock; none: free choice
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		string held = loadoutManager.QM_GetLockedRole(playerId);
		return SCR_BaseEditorAttributeVar.CreateInt(ids.Find(held) + 1);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		int playerId = GetPlayerId(item);
		if (!var || playerId <= 0 || !MayChange() || !QM_Authority.IsAuthority())
			return;

		int index = var.GetInt();
		if (index <= 0)
		{
			QM_RoleService.ReleaseRole_S(playerId, playerID);
			return;
		}

		array<string> ids = {};
		array<string> names = {};
		QM_LockerEditorAttributes.GetRoleChoices(ids, names);
		if (index > ids.Count())
			return;

		string roleId = ids[index - 1];
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (loadoutManager.QM_GetGrantedRole(playerId) == roleId)
			return;

		string factionKey;
		SCR_FactionManager factionManager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (factionManager)
		{
			// SCR_FactionManager.c:240
			Faction faction = factionManager.GetPlayerFaction(playerId);
			if (faction)
				factionKey = faction.GetFactionKey();
		}

		QM_RoleSlotLoadout slot = loadoutManager.QM_FindRoleSlot(factionKey, roleId);
		if (!slot)
		{
			QM_Log.Warn("Roles", "QM_Role_Refused", string.Format("Game Master %1: faction '%2' of player %3 has no role %4", playerID, factionKey, playerId, roleId));
			return;
		}

		QM_RoleService.GrantRole_S(playerId, slot, playerID);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();

		SCR_EditorAttributeFloatStringValueHolder free = new SCR_EditorAttributeFloatStringValueHolder();
		free.SetName("#QM_Role_FreeChoice");
		free.SetFloatValue(0);
		m_aValues.Insert(free);

		array<string> ids = {};
		array<string> names = {};
		QM_LockerEditorAttributes.GetRoleChoices(ids, names);
		foreach (int i, string name : names)
		{
			SCR_EditorAttributeFloatStringValueHolder value = new SCR_EditorAttributeFloatStringValueHolder();
			value.SetName(name);
			value.SetFloatValue(i + 1);
			m_aValues.Insert(value);
		}
	}
}
