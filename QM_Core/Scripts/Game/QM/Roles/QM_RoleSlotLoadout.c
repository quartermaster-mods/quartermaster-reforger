//! One deploy menu slot of the fixed QM role pool (design: Roles, spawn and restart).
//! Every machine creates the same slots in the same order (QM_LoadoutManager); the replicated role slot
//! table decides which role, faction and name a slot shows. An inactive slot has no faction, so vanilla
//! faction filters never return it.
class QM_RoleSlotLoadout : SCR_FactionPlayerLoadout
{
	protected string m_sQM_RoleId;
	protected bool m_bQM_Active;

	//------------------------------------------------------------------------------------------------
	void QM_Apply(string factionKey, string roleId, string name, ResourceName prefab)
	{
		m_bQM_Active = !roleId.IsEmpty();
		m_sQM_RoleId = roleId;
		m_sAffiliatedFaction = factionKey;
		m_sLoadoutName = name;
		m_sLoadoutResource = prefab;
	}

	//------------------------------------------------------------------------------------------------
	void QM_Clear()
	{
		QM_Apply(string.Empty, string.Empty, string.Empty, ResourceName.Empty);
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
	override bool IsLoadoutAvailable(int playerId)
	{
		return m_bQM_Active;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsLoadoutAvailableClient()
	{
		return m_bQM_Active;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called by SCR_BaseGameMode.OnPlayerSpawnFinalize_S (SCR_BaseGameMode.c:1481)
	override void OnLoadoutSpawned(GenericEntity pOwner, int playerId)
	{
		super.OnLoadoutSpawned(pOwner, playerId);
		QM_RoleService.OnRoleSpawned(pOwner, playerId, m_sQM_RoleId);
	}
}
