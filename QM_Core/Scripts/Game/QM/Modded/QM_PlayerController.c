//! Owner messages between the server and one player (design: Architecture, messages).
//! Same pattern as other production mods: RplRpc methods on a modded SCR_PlayerController, which every player has.
//! On a listen host or in single player the authority is also the owner; then the call is made directly.
modded class SCR_PlayerController
{
	//! Spawn rules of this player (QM_SpawnRules.Encode), set by the server, read by the owner's deploy menu
	[RplProp(onRplName: "QM_OnSpawnRulesChanged")]
	protected string m_sQM_SpawnRules;

	protected ref QM_SpawnRules m_QM_SpawnRules;

	//! Item rules of this player (QM_ClientRules.EncodeFor), last sent by the server. Sent in parts by owner RPC
	//! (QM_RpcDo_ItemRulesPart): one replicated string of about 9000 characters or more did not arrive whole, the
	//! owner then read a profile without groups and hid every item (group server, 10 December 2026: 547 GUIDs
	//! switched off in the arsenal browser).
	protected string m_sQM_ItemRules;
	//! Server: number of the last rules sent, so the owner drops the parts of an older one
	protected int m_iQM_ItemRulesSerial;
	//! Owner: parts of the rules being received
	protected ref array<string> m_aQM_ItemRulesParts;
	protected int m_iQM_ItemRulesPartsSerial = -1;
	protected int m_iQM_ItemRulesPartsMissing;

	//! Characters per part; well below the length that failed
	static const int QM_ITEM_RULES_PART = 2000;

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
	//! Server: sends new item rules to the owner in parts of QM_ITEM_RULES_PART characters. Called with every spawn
	//! (QM_SpawnService.Publish), so a player who joins late gets them as well.
	//! Sent again even if unchanged (an RPC is not kept for the owner as a replicated value was); Publish runs only
	//! after login, audit, spawn and a rule change.
	void QM_SetItemRules_S(string encoded)
	{
		if (QM_IsLocalOnAuthority())
		{
			if (encoded == m_sQM_ItemRules)
				return;

			m_sQM_ItemRules = encoded;
			QM_ClientRules.OnReceived(m_sQM_ItemRules);
			return;
		}

		m_sQM_ItemRules = encoded;

		m_iQM_ItemRulesSerial++;
		int length = encoded.Length();
		int count = Math.Max(1, (length + QM_ITEM_RULES_PART - 1) / QM_ITEM_RULES_PART);
		for (int i = 0; i < count; i++)
		{
			int start = i * QM_ITEM_RULES_PART;
			int partLength = Math.Min(QM_ITEM_RULES_PART, length - start);
			string part;
			if (partLength > 0)
				part = encoded.Substring(start, partLength);

			Rpc(QM_RpcDo_ItemRulesPart, m_iQM_ItemRulesSerial, i, count, part);
		}

		QM_Log.Info("Arsenal", "QM_Rules_Sent", string.Format("player %1: item rules sent, %2 characters in %3 parts (rules %4)", GetPlayerId(), length, count, m_iQM_ItemRulesSerial));
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: one part of the item rules; evaluates them once all parts of the same rules are there
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_ItemRulesPart(int serial, int index, int count, string part)
	{
		if (count < 1 || index < 0 || index >= count)
			return;

		if (serial != m_iQM_ItemRulesPartsSerial || !m_aQM_ItemRulesParts || m_aQM_ItemRulesParts.Count() != count)
		{
			if (m_iQM_ItemRulesPartsMissing > 0 && m_iQM_ItemRulesPartsSerial >= 0)
				QM_Log.Warn("Arsenal", "QM_Rules_Received", string.Format("item rules %1 dropped with %2 parts missing, newer rules %3 arrive", m_iQM_ItemRulesPartsSerial, m_iQM_ItemRulesPartsMissing, serial));

			m_iQM_ItemRulesPartsSerial = serial;
			m_aQM_ItemRulesParts = {};
			m_aQM_ItemRulesParts.Resize(count);
			m_iQM_ItemRulesPartsMissing = count;
		}

		if (m_aQM_ItemRulesParts[index].IsEmpty())
			m_iQM_ItemRulesPartsMissing--;

		m_aQM_ItemRulesParts[index] = part;
		if (m_iQM_ItemRulesPartsMissing > 0)
			return;

		string encoded;
		foreach (string received : m_aQM_ItemRulesParts)
			encoded += received;

		m_aQM_ItemRulesParts = null;
		m_iQM_ItemRulesPartsMissing = 0;
		QM_Log.Info("Arsenal", "QM_Rules_Received", string.Format("item rules %1: %2 characters in %3 parts", serial, encoded.Length(), count));
		QM_ClientRules.OnReceived(encoded);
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
	//! Client: asks the server for the loadouts this player may take at the locker (null: an unrestricted one)
	void QM_RequestOffer(IEntity locker = null)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Offer(lockerId);
		else
			Rpc(QM_RpcAsk_Offer, lockerId);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_EntityHelper.RplIdToEntity (SCR_EntityHelper.c:521); an unknown ID gives the unrestricted offer
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Offer(RplId lockerId)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_LockerService.SendOffer(this, null, locker);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: saves the player's current gear as a new loadout with the name from the name dialog
	//! \param roleChoice the roles the loadout is for: empty = the player's own QM role, "*" = every role, else a role ID
	//! \param factionChoice the factions: empty = the player's own, "OWN, X" a list, "*" every faction
	void QM_RequestCapture(IEntity locker, string name, string roleChoice = string.Empty, string factionChoice = string.Empty)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Capture(lockerId, name, roleChoice, factionChoice);
		else
			Rpc(QM_RpcAsk_Capture, lockerId, name, roleChoice, factionChoice);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Capture(RplId lockerId, string name, string roleChoice, string factionChoice)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_LockerService.Capture(GetControlledEntity(), locker, name, roleChoice, factionChoice);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (Game Master, Quartermaster toolbar button): reload the QM files or save the settings on the server
	void QM_RequestConfigAction(int action)
	{
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_ConfigAction(action);
		else
			Rpc(QM_RpcAsk_ConfigAction, action);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_ConfigAction(int action)
	{
		QM_ConfigMenu.HandleAction_S(GetPlayerId(), action);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends the offer (names separated by line breaks) for lockers with the given state key, the remaining
	//! cooldown, the capture right, the name of the player's QM role (empty: none) and, for admins, the loadout
	//! overwrite and delete act on; menu, faceChoice: locker.menu and locker.faceChoice from quartermaster.json
	void QM_SendOffer(string lockerKey, string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId, bool menu, bool faceChoice)
	{
		// Rpc takes at most eight arguments: the two switches travel as bits
		int switches;
		if (menu)
			switches |= 1;
		if (faceChoice)
			switches |= 2;

		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Offer(lockerKey, names, cooldownLeftSec, canCapture, roleName, editName, editId, switches);
		else
			Rpc(QM_RpcDo_Offer, lockerKey, names, cooldownLeftSec, canCapture, roleName, editName, editId, switches);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Offer(string lockerKey, string names, int cooldownLeftSec, bool canCapture, string roleName, string editName, string editId, int switches)
	{
		QM_ClientState.SetOffer(lockerKey, names, cooldownLeftSec, canCapture, roleName, editName, editId, (switches & 1) != 0, (switches & 2) != 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (locker menu): asks for the item list of the loadout in this slot of the player's offer at the locker
	void QM_RequestPreview(IEntity locker, int slot)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Preview(lockerId, slot);
		else
			Rpc(QM_RpcAsk_Preview, lockerId, slot);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Preview(RplId lockerId, int slot)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_LockerService.SendPreview(this, locker, slot);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the item list and the appearance (QM_LoadoutItems) of one slot; cost -1: loadouts are free here
	void QM_SendPreview(int slot, string name, int cost, string items, string appearance)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Preview(slot, name, cost, items, appearance);
		else
			Rpc(QM_RpcDo_Preview, slot, name, cost, items, appearance);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Preview(int slot, string name, int cost, string items, string appearance)
	{
		QM_LockerDialog.OnPreview(slot, name, cost, items, appearance);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (locker menu): takes the loadout in this slot; name: the loadout the player saw, so a changed offer
	//! never gives another one
	//! \param name the loadout name the player saw in the slot; \param id its ID if the player gets IDs, else empty
	void QM_RequestTake(IEntity locker, int slot, string name, string id = string.Empty)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Take(lockerId, slot, name, id);
		else
			Rpc(QM_RpcAsk_Take, lockerId, slot, name, id);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Take(RplId lockerId, int slot, string name, string id)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_LockerService.TakeChecked(this, locker, slot, name, id);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (locker menu): the face picked for the player's faction (QM_FaceService)
	void QM_RequestFace(IEntity locker, string head)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Face(lockerId, head);
		else
			Rpc(QM_RpcAsk_Face, lockerId, head);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Face(RplId lockerId, string head)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_FaceService.Choose_S(GetPlayerId(), locker, head);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (locker menu, admin view): one loadout management action (QM_LockerDialog.MANAGE_*)
	void QM_RequestManage(IEntity locker, int action, string id, string text)
	{
		RplId lockerId = SCR_EntityHelper.EntityToRplId(locker);
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Manage(lockerId, action, id, text);
		else
			Rpc(QM_RpcAsk_Manage, lockerId, action, id, text);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Manage(RplId lockerId, int action, string id, string text)
	{
		IEntity locker;
		if (lockerId.IsValid())
			locker = SCR_EntityHelper.RplIdToEntity(lockerId);

		QM_LockerService.Manage(this, locker, action, id, text);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the admin view's list (QM_LockerService.SendManageList)
	void QM_SendManageList(string list)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_ManageList(list);
		else
			Rpc(QM_RpcDo_ManageList, list);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_ManageList(string list)
	{
		QM_LockerDialog.OnManageList(list);
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: a request of the arsenal browser (QM_ArsenalBrowser.Handle_S)
	void QM_RequestArsenal(int action, string factionKey, string target, string arg)
	{
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Arsenal(action, factionKey, target, arg);
		else
			Rpc(QM_RpcAsk_Arsenal, action, factionKey, target, arg);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Arsenal(int action, string factionKey, string target, string arg)
	{
		QM_ArsenalBrowser.Handle_S(GetPlayerId(), action, factionKey, target, arg);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: an answer for the arsenal browser dialog
	void QM_SendArsenal(int action, string payload)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Arsenal(action, payload);
		else
			Rpc(QM_RpcDo_Arsenal, action, payload);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Arsenal(int action, string payload)
	{
		QM_ArsenalBrowserDialog.OnAnswer(action, payload);
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: a request of the role manager (QM_RoleManager.Handle_S)
	void QM_RequestRoles(int action, string arg)
	{
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Roles(action, arg);
		else
			Rpc(QM_RpcAsk_Roles, action, arg);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Roles(int action, string arg)
	{
		QM_RoleManager.Handle_S(GetPlayerId(), action, arg);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: an answer for the role manager dialog
	void QM_SendRoles(int action, string payload)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Roles(action, payload);
		else
			Rpc(QM_RpcDo_Roles, action, payload);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Roles(int action, string payload)
	{
		QM_RoleManagerDialog.OnAnswer(action, payload);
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
