//! What vanilla does to groups while groups.json is in charge (sources.groups "muster")

//------------------------------------------------------------------------------------------------
//! Vanilla clears a group's name and description whenever its leader changes and when the last player leaves
//! (SCR_AIGroup.c:1313, 1340, 1554); a group of groups.json gets its own back. A name the leader types stays until then.
modded class SCR_AIGroup
{
	//------------------------------------------------------------------------------------------------
	override void SetCustomName(string name, int authorID)
	{
		if (name.IsEmpty())
		{
			QM_MusterGroup entry = QM_MusterEntry();
			if (entry)
				name = entry.m_sName;
		}

		super.SetCustomName(name, authorID);
	}

	//------------------------------------------------------------------------------------------------
	override void SetCustomDescription(string desc, int authorID)
	{
		if (desc.IsEmpty())
		{
			QM_MusterGroup entry = QM_MusterEntry();
			if (entry)
				desc = entry.m_sDescription;
		}

		super.SetCustomDescription(desc, authorID);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: \return this group's groups.json entry, or null
	protected QM_MusterGroup QM_MusterEntry()
	{
		if (!Replication.IsServer() || !IsPlayable())
			return null;

		QM_MusterGroups provider = QM_MusterGroups.Cast(QM_SourceRegistry.GetGroups());
		if (!provider)
			return null;

		return provider.FindEntry(this);
	}
}

//------------------------------------------------------------------------------------------------
//! allowPlayerGroups false on the server; vanilla only hides the button (SCR_GroupsManagerComponent.CanCreateNewGroup).
//! While a group has room the request is refused, and a player without a group joins that one. With every group full
//! a new group is still made: without one the player could not deploy at all (SCR_DeployMenuBase.c:908-911).
modded class SCR_PlayerControllerGroupComponent
{
	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override void RPC_AskCreateGroup()
	{
		if (!QM_RefuseNewGroup())
			super.RPC_AskCreateGroup();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	override void RpcAsk_CreateGroupWithData(SCR_EGroupRole groupRole, bool isPrivate, string name, string description, bool joinGroup)
	{
		if (!QM_RefuseNewGroup())
			super.RpcAsk_CreateGroupWithData(groupRole, isPrivate, name, description, joinGroup);
	}

	//------------------------------------------------------------------------------------------------
	protected bool QM_RefuseNewGroup()
	{
		QM_MusterGroups provider = QM_MusterGroups.Cast(QM_SourceRegistry.GetGroups());
		SCR_GroupsManagerComponent manager = SCR_GroupsManagerComponent.GetInstance();
		if (!provider || provider.m_bAllowPlayerGroups || !manager)
			return false;

		int playerId = GetPlayerID();
		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		if (!faction)
			return false;

		SCR_AIGroup current = manager.GetPlayerGroup(playerId);
		SCR_AIGroup open = manager.GetFirstNotFullForFaction(faction, current, true);
		if (!current && !open)
			return false;

		QM_Log.Info("Muster", "QM_Muster_NewGroupRefused", string.Format("player %1 may not create a group (allowPlayerGroups)", playerId));
		if (!current)
			RPC_AskJoinGroup(open.GetGroupID());

		return true;
	}
}
