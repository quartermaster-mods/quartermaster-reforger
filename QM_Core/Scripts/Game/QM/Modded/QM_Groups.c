//! Group access through the group provider (sources.groups, QM_GroupProvider). With the default "vanilla" provider
//! nothing changes; QM Muster refuses players who are not on a group's list.

//------------------------------------------------------------------------------------------------
modded class SCR_PlayerControllerGroupComponent
{
	//------------------------------------------------------------------------------------------------
	//! SCR_PlayerControllerGroupComponent.c:136. The server checks every join request here (RPC_AskJoinGroup :946),
	//! so a refusal also holds against a request that did not come through the menu. Clients keep the vanilla answer:
	//! they do not know the access lists, the server decides.
	override bool CanPlayerJoinGroup(int playerID, notnull SCR_AIGroup group)
	{
		if (!super.CanPlayerJoinGroup(playerID, group))
			return false;

		if (!Replication.IsServer())
			return true;

		QM_GroupProvider provider = QM_SourceRegistry.GetGroups();
		if (!provider)
			return true;

		string reason;
		if (provider.MayJoin(playerID, group, reason))
			return true;

		// The menus and the invite check call this too, several times per click: tell the player once per few seconds
		float now = GetGame().GetWorld().GetWorldTime();
		if (playerID == m_iQM_LastRefusedPlayer && now - m_fQM_LastRefusedAt < QM_REFUSAL_REPEAT_MS)
			return false;

		m_iQM_LastRefusedPlayer = playerID;
		m_fQM_LastRefusedAt = now;
		QM_Log.Info("Groups", "QM_Group_Refused", string.Format("player %1 may not join group %2 (%3): %4", playerID, group.GetGroupID(), group.GetCustomName(), reason));
		// Hints are hidden behind the deploy menu; the vanilla notification ("request refused") shows there.
		// SCR_NotificationsComponent.c:240, same call as SCR_PlayerControllerGroupComponent.RPC_CancelJoinPrivateGroup
		SCR_NotificationsComponent.SendToPlayer(playerID, ENotification.GROUPS_REQUEST_DENIED);
		QM_LockerService.Notify(playerID, "QM_Group_NotOnList", group.GetCustomName());
		return false;
	}

	protected static const float QM_REFUSAL_REPEAT_MS = 3000;
	protected int m_iQM_LastRefusedPlayer = -1;
	protected float m_fQM_LastRefusedAt;
}

//------------------------------------------------------------------------------------------------
modded class SCR_GroupsManagerComponent
{
	//------------------------------------------------------------------------------------------------
	//! SCR_GroupsManagerComponent.c:1328, same loop: vanilla puts a player into the first group with room (spawn,
	//! faction change, SCR_GroupsManagerComponent.c:1112, 1165); a group only listed players may join is skipped.
	//! The deploy menu picks on the client (SCR_GroupRequestUIComponent.c:325), which knows the replicated flag only.
	override SCR_AIGroup GetFirstNotFullForFaction(notnull Faction faction, SCR_AIGroup ownGroup = null, bool respectPrivate = false)
	{
		QM_GroupProvider provider;
		if (Replication.IsServer())
			provider = QM_SourceRegistry.GetGroups();

		SCR_AIGroup first = super.GetFirstNotFullForFaction(faction, ownGroup, respectPrivate);
		if (!first || !QM_IsRestricted(provider, first))
			return first;

		array<SCR_AIGroup> factionGroups = GetPlayableGroupsByFaction(faction);
		if (!factionGroups)
			return null;

		foreach (SCR_AIGroup group : factionGroups)
		{
			if (!group || group.IsFull() || group == ownGroup || (respectPrivate && group.IsPrivate()))
				continue;

			if (!QM_IsRestricted(provider, group))
				return group;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool QM_IsRestricted(QM_GroupProvider provider, notnull SCR_AIGroup group)
	{
		return group.QM_IsRestricted() || (provider && provider.IsRestricted(group));
	}
}

//------------------------------------------------------------------------------------------------
//! Tells clients which groups have an access list, never who is on it
modded class SCR_AIGroup
{
	[RplProp()]
	protected bool m_bQM_Restricted;

	//------------------------------------------------------------------------------------------------
	//! Server: called by a group provider for a group that only listed players may join
	void QM_SetRestricted(bool restricted)
	{
		if (restricted == m_bQM_Restricted)
			return;

		m_bQM_Restricted = restricted;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	bool QM_IsRestricted()
	{
		return m_bQM_Restricted;
	}
}
