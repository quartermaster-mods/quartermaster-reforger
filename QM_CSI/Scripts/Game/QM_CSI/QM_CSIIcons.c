//! QM CSI: Coalition Squad Interface shows the QM role of a player (design: Coalition Squad Interface compat).
//! QM draws nothing itself; it sets CSI's override icon from the role's iconLabel on the server, when the role
//! spawns or changes and again after CSI resets it on a group change. Uses CSI internals, not a public API:
//! CSI_RplBroadcastManager.UpdatePlayerOverrideIcon (CSI_RplBroadcastManager.c:73, server, broadcasts),
//! CSI_EOverrideIcon (CSI_Enums.c:152), reset in CSI_PlayerDataManager.ClearGroupSpecificData (CSI_PlayerDataManager.c:198-209).
//! Leadership stays with CSI: squad and team leader icons come from the group and rank above the override.
class QM_CSIIcons
{
	//! Players whose icon QM set: only theirs is cleared again, an icon chosen in CSI itself stays
	protected static ref set<int> s_aIconSet;

	//------------------------------------------------------------------------------------------------
	//! \return CSI's override icon for a vanilla role label (roles.json iconLabel); AUTO for the rest, which
	//! CSI then works out from the gear (CSI_ClientSystem.c:207-212)
	static CSI_EOverrideIcon IconFor(string iconLabel)
	{
		switch (iconLabel)
		{
			case "ROLE_RADIOOPERATOR": return CSI_EOverrideIcon.RTO;
			case "ROLE_SAPPER": return CSI_EOverrideIcon.ENG;
			case "ROLE_ANTITANK": return CSI_EOverrideIcon.AT;
			case "ROLE_SHARPSHOOTER": return CSI_EOverrideIcon.SNIPER;
			case "ROLE_GRENADIER": return CSI_EOverrideIcon.GREN;
			case "ROLE_MACHINEGUNNER": return CSI_EOverrideIcon.MG;
			case "ROLE_MEDIC": return CSI_EOverrideIcon.MEDIC;
		}

		return CSI_EOverrideIcon.AUTO;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: subscribes to QM's role events
	static void Init()
	{
		QM_Api.GetOnRoleSpawned().Insert(OnRole);
		QM_Api.GetOnRoleChanged().Insert(OnRole);
		QM_Log.Info("CSI", "QM_CSI_Ready", "role icons go to Coalition Squad Interface");
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnRole(int playerId, string roleId)
	{
		Apply(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sets the player's CSI override icon from their QM role (AUTO without a role or a matching label)
	static void Apply(int playerId)
	{
		CSI_RplBroadcastManager broadcast = CSI_RplBroadcastManager.GetInstance();
		if (!broadcast || playerId <= 0)
			return;

		string label;
		QM_Role role = QM_Api.GetRole(playerId);
		if (role)
			label = role.m_sIconLabel;

		if (!s_aIconSet)
			s_aIconSet = new set<int>();

		if (role)
			s_aIconSet.Insert(playerId);
		else if (!s_aIconSet.Contains(playerId))
			return;
		else
			s_aIconSet.RemoveItem(playerId);

		broadcast.UpdatePlayerOverrideIcon(playerId, IconFor(label));
	}
}

//------------------------------------------------------------------------------------------------
//! CSI clears the override icon when a player joins another group; the QM role icon goes back on
modded class CSI_PlayerDataManager
{
	//------------------------------------------------------------------------------------------------
	override void ClearGroupSpecificData(PlayerId playerID)
	{
		super.ClearGroupSpecificData(playerID);
		if (Replication.IsServer())
			QM_CSIIcons.Apply(playerID);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_BaseGameMode
{
	//------------------------------------------------------------------------------------------------
	protected override void OnGameStart()
	{
		super.OnGameStart();
		if (!IsMaster())
			return;

		QM_CSIIcons.Init();

#ifdef QM_SELFTEST
		string value;
		if (System.GetCLIParam("qmSelfTest", value))
			GetGame().GetCallqueue().CallLater(QM_CSISelfTest, 3000, false);
#endif
	}

	//------------------------------------------------------------------------------------------------
	//! Every spawn: a role that does not come from a QM slot (a CMA kit) raises no QM role event
	override void OnPlayerSpawnFinalize_S(SCR_SpawnRequestComponent requestComponent, SCR_SpawnHandlerComponent handlerComponent, SCR_SpawnData data, IEntity entity)
	{
		super.OnPlayerSpawnFinalize_S(requestComponent, handlerComponent, data, entity);
		if (IsMaster() && requestComponent)
			QM_CSIIcons.Apply(requestComponent.GetPlayerId());
	}

#ifdef QM_SELFTEST
	//------------------------------------------------------------------------------------------------
	//! The label mapping and that CSI's managers exist in the scenario
	protected void QM_CSISelfTest()
	{
		bool mapping = QM_CSIIcons.IconFor("ROLE_ANTITANK") == CSI_EOverrideIcon.AT && QM_CSIIcons.IconFor("ROLE_MEDIC") == CSI_EOverrideIcon.MEDIC && QM_CSIIcons.IconFor("ROLE_RADIOOPERATOR") == CSI_EOverrideIcon.RTO && QM_CSIIcons.IconFor("ROLE_RIFLEMAN") == CSI_EOverrideIcon.AUTO && QM_CSIIcons.IconFor(string.Empty) == CSI_EOverrideIcon.AUTO;
		bool managers = CSI_RplBroadcastManager.GetInstance() && CSI_PlayerDataManager.GetInstance();
		string result = string.Format("mapping %1, CSI managers present %2", mapping, managers);
		if (mapping)
			QM_Log.Info("Test", "QM_SelfTest_CSI", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "csi: " + result);
	}
#endif
}
