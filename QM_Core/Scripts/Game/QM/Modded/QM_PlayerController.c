//! Owner messages between the server and one player (design: Architecture, messages).
//! Same pattern as other production mods: RplRpc methods on a modded SCR_PlayerController, which every player has.
//! On a listen host or in single player the authority is also the owner; then the call is made directly.
modded class SCR_PlayerController
{
	//! Spawn rules of this player (QM_SpawnRules.Encode), set by the server, read by the owner's deploy menu
	[RplProp(onRplName: "QM_OnSpawnRulesChanged")]
	protected string m_sQM_SpawnRules;

	protected ref QM_SpawnRules m_QM_SpawnRules;

	//! Item rules of this player (QM_ClientRules.EncodeFor), set by the server, evaluated by the owner
	[RplProp(onRplName: "QM_OnItemRulesChanged")]
	protected string m_sQM_ItemRules;

	//------------------------------------------------------------------------------------------------
	//! Server: replicates new spawn rules to the owner (RplProp, so a late join gets them as well)
	void QM_SetSpawnRules_S(string encoded)
	{
		if (encoded == m_sQM_SpawnRules)
			return;

		m_sQM_SpawnRules = encoded;
		m_QM_SpawnRules = null;
		Replication.BumpMe();
		QM_SpawnRules.GetOnClientRulesChanged().Invoke();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnSpawnRulesChanged()
	{
		m_QM_SpawnRules = null;
		QM_SpawnRules.GetOnClientRulesChanged().Invoke();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: replicates new item rules to the owner (RplProp, so a late join gets them as well)
	void QM_SetItemRules_S(string encoded)
	{
		if (encoded == m_sQM_ItemRules)
			return;

		m_sQM_ItemRules = encoded;
		Replication.BumpMe();
		if (QM_IsLocalOnAuthority())
			QM_ClientRules.OnReceived(m_sQM_ItemRules);
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_OnItemRulesChanged()
	{
		QM_ClientRules.OnReceived(m_sQM_ItemRules);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the replicated spawn rules, or null before the server sent them
	QM_SpawnRules QM_GetSpawnRules()
	{
		if (!m_QM_SpawnRules && !m_sQM_SpawnRules.IsEmpty())
			m_QM_SpawnRules = QM_SpawnRules.Decode(m_sQM_SpawnRules);

		return m_QM_SpawnRules;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if this controller belongs to the local player on the authority (host or single player)
	protected bool QM_IsLocalOnAuthority()
	{
		return QM_Authority.IsAuthority() && GetPlayerId() == SCR_PlayerController.GetLocalPlayerId();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: shows a player text by key on this player's screen
	void QM_Notify(string key, string p1 = string.Empty, string p2 = string.Empty)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Notify(key, p1, p2);
		else
			Rpc(QM_RpcDo_Notify, key, p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Notify(string key, string p1, string p2)
	{
		QM_ClientState.OnNotify(key, p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: asks the server for the loadouts this player may take
	void QM_RequestOffer()
	{
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Offer();
		else
			Rpc(QM_RpcAsk_Offer);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Offer()
	{
		QM_LockerService.SendOffer(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends the offer (names separated by line breaks), the remaining cooldown, the capture right and
	//! the name of the player's QM role (empty: none) and, for admins, the loadout overwrite and delete act on
	void QM_SendOffer(string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Offer(names, cooldownLeftSec, canCapture, roleName, editName, editId);
		else
			Rpc(QM_RpcDo_Offer, names, cooldownLeftSec, canCapture, roleName, editName, editId);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Offer(string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId)
	{
		QM_ClientState.SetOffer(names, cooldownLeftSec, canCapture, roleName, editName, editId);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: asks the owner for its quick bar after a capture (QM_QuickSlots)
	void QM_AskQuickSlots()
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_AskQuickSlots();
		else
			Rpc(QM_RpcDo_AskQuickSlots);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_AskQuickSlots()
	{
		string encoded = QM_QuickSlots.ReadLocal();
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_ReportQuickSlots(encoded);
		else
			Rpc(QM_RpcAsk_ReportQuickSlots, encoded);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_ReportQuickSlots(string encoded)
	{
		QM_QuickSlots.OnReported(GetPlayerId(), encoded);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends the stored quick bar of an applied loadout to the owner
	void QM_SendQuickSlots(string encoded)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_QuickSlots(encoded);
		else
			Rpc(QM_RpcDo_QuickSlots, encoded);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_QuickSlots(string encoded)
	{
		QM_QuickSlots.ApplyLocal(encoded);
	}
}
