//! One deploy menu slot of the fixed QM role pool (design: Roles, spawn and restart).
//! Every machine creates the same slots in the same order (QM_LoadoutManager); the replicated role slot
//! table decides which role, faction and name a slot shows. An inactive slot has no faction, so vanilla
//! faction filters never return it.
class QM_RoleSlotLoadout : SCR_FactionPlayerLoadout
{
	protected string m_sQM_RoleId;
	protected bool m_bQM_Active;
	protected ResourceName m_sQM_IconPrefab;
	protected ResourceName m_sQM_PreviewPrefab;
	protected int m_iQM_Limit;
	protected bool m_bQM_GmOnly;

	//------------------------------------------------------------------------------------------------
	void QM_Apply(string factionKey, string roleId, string name, ResourceName prefab, ResourceName iconPrefab, int limit, ResourceName previewPrefab = ResourceName.Empty, bool gmOnly = false)
	{
		m_bQM_GmOnly = gmOnly;
		m_sQM_PreviewPrefab = previewPrefab;
		m_iQM_Limit = limit;
		m_sQM_IconPrefab = iconPrefab;
		m_bQM_Active = !roleId.IsEmpty();
		m_sQM_RoleId = roleId;
		m_sAffiliatedFaction = factionKey;
		m_sLoadoutName = name;
		m_sLoadoutResource = prefab;
	}

	//------------------------------------------------------------------------------------------------
	void QM_Clear()
	{
		QM_Apply(string.Empty, string.Empty, string.Empty, ResourceName.Empty, ResourceName.Empty, 0);
	}

	//------------------------------------------------------------------------------------------------
	string QM_GetRoleId()
	{
		return m_sQM_RoleId;
	}

	//------------------------------------------------------------------------------------------------
	bool QM_IsActive()
	{
		return m_bQM_Active;
	}

	//------------------------------------------------------------------------------------------------
	//! roles.json gmOnly: only a player the Game Master gave this role may take it
	bool QM_IsGmOnly()
	{
		return m_bQM_GmOnly;
	}

	//------------------------------------------------------------------------------------------------
	//! Players per group or faction (roles.limitScope), 0 = no limit
	int QM_GetLimit()
	{
		return m_iQM_Limit;
	}

	//------------------------------------------------------------------------------------------------
	//! Deploy menu icon of a QM slot, taken from the icon character (see QM_RoleService.ResolveIconPrefab).
	//! Same lookup as SCR_LoadoutButton.GetUIInfo (SCR_LoadoutRequestUIComponent.c:956). Null: not a QM slot
	//! or no icon character, then the vanilla lookup on the spawn prefab applies.
	static SCR_EditableEntityUIInfo QM_GetIconInfo(SCR_BasePlayerLoadout loadout)
	{
		QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
		if (!slot || slot.m_sQM_IconPrefab.IsEmpty())
			return null;

		Resource resource = Resource.Load(slot.m_sQM_IconPrefab);
		if (!resource || !resource.IsValid())
			return null;

		IEntityComponentSource source = SCR_BaseContainerTools.FindComponentSource(resource, "SCR_EditableCharacterComponent");
		if (!source)
			return null;

		return SCR_EditableEntityUIInfo.Cast(BaseContainerTools.CreateInstanceFromContainer(source.GetObject("m_UIInfo")));
	}

	//------------------------------------------------------------------------------------------------
	//! Character the deploy menu preview shows for a QM slot (see QM_RoleService.ResolvePreviewPrefab).
	//! Empty: not a QM slot or the spawn prefab is the right one, then the vanilla preview applies.
	static ResourceName QM_GetPreviewPrefab(SCR_BasePlayerLoadout loadout)
	{
		QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
		if (!slot || slot.m_sQM_PreviewPrefab == slot.m_sLoadoutResource)
			return ResourceName.Empty;

		return slot.m_sQM_PreviewPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! Full and locked-out roles are unavailable; the deploy menu then hides them (SCR_LoadoutRequestUIComponent.c:285)
	override bool IsLoadoutAvailable(int playerId)
	{
		string reason;
		return m_bQM_Active && GetGame().GetLoadoutManager().QM_CanTakeRole(this, playerId, reason);
	}

	//------------------------------------------------------------------------------------------------
	override bool IsLoadoutAvailableClient()
	{
		string reason;
		return m_bQM_Active && GetGame().GetLoadoutManager().QM_CanTakeRole(this, SCR_PlayerController.GetLocalPlayerId(), reason);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called by SCR_BaseGameMode.OnPlayerSpawnFinalize_S (SCR_BaseGameMode.c:1481)
	override void OnLoadoutSpawned(GenericEntity pOwner, int playerId)
	{
		super.OnLoadoutSpawned(pOwner, playerId);
		QM_RoleService.OnRoleSpawned(pOwner, playerId, m_sQM_RoleId);
	}
}
