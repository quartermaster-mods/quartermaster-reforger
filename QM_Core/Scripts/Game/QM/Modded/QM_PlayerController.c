//! Owner messages between the server and one player (design: Architecture, messages).
//! Same pattern as other production mods: RplRpc methods on a modded SCR_PlayerController, which every player has.
//! On a listen host or in single player the authority is also the owner; then the call is made directly.
modded class SCR_PlayerController
{
	//! Spawn rules of this player (QM_SpawnRules.Encode), set by the server, read by the owner's deploy menu
	[RplProp(onRplName: "QM_OnSpawnRulesChanged")]
	protected string m_sQM_SpawnRules;

	protected ref QM_SpawnRules m_QM_SpawnRules;

	//! Item rules of the local player on a listen host (QM_ClientRules.EncodeFor), to skip sending them unchanged
	protected string m_sQM_ItemRules;
	//! Long messages (QM_Message): the last serial sent and the parts arriving, one per direction
	protected int m_iQM_MessageSerial;
	protected ref QM_MessageAssembler m_QM_Assembler;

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
	//! Server: sends new item rules to the owner. Called with every spawn (QM_SpawnService.Publish), so a player who
	//! joins late gets them as well; sent again even if unchanged (an RPC is not kept for the owner as a replicated
	//! value was).
	void QM_SetItemRules_S(string encoded)
	{
		if (QM_IsLocalOnAuthority())
		{
			if (encoded == m_sQM_ItemRules)
				return;

			// Only the local player's rules are kept: a remote player gets them again with each spawn anyway
			m_sQM_ItemRules = encoded;
		}

		int parts = QM_SendToOwner(QM_Message.RULES, {encoded});
		if (!QM_IsLocalOnAuthority())
			QM_Log.Info("Arsenal", "QM_Rules_Sent", string.Format("player %1: item rules sent, %2 characters in %3 parts", GetPlayerId(), encoded.Length(), parts));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: one long message to this player's owner (QM_Message). On a listen host or in single player the
	//! owner is local and gets the fields directly. \return the number of parts sent
	protected int QM_SendToOwner(int channel, notnull array<string> fields)
	{
		if (QM_IsLocalOnAuthority())
		{
			QM_OnOwnerMessage(channel, fields);
			return 0;
		}

		array<string> parts = {};
		QM_Message.Cut(QM_Message.Pack(fields), parts);
		m_iQM_MessageSerial++;
		foreach (int i, string part : parts)
			Rpc(QM_RpcDo_Part, channel, m_iQM_MessageSerial, i, parts.Count(), part);

		return parts.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: one long message to the server (QM_Message)
	protected void QM_SendToServer(int channel, notnull array<string> fields)
	{
		if (QM_Authority.IsAuthority())
		{
			QM_OnServerMessage(channel, fields);
			return;
		}

		array<string> parts = {};
		QM_Message.Cut(QM_Message.Pack(fields), parts);
		m_iQM_MessageSerial++;
		foreach (int i, string part : parts)
			Rpc(QM_RpcAsk_Part, channel, m_iQM_MessageSerial, i, parts.Count(), part);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Part(int channel, int serial, int index, int count, string part)
	{
		array<string> fields = {};
		if (QM_Assemble(channel, serial, index, count, part, fields))
			QM_OnOwnerMessage(channel, fields);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Part(int channel, int serial, int index, int count, string part)
	{
		array<string> fields = {};
		if (QM_Assemble(channel, serial, index, count, part, fields))
			QM_OnServerMessage(channel, fields);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the message is complete and unpacked into outFields
	protected bool QM_Assemble(int channel, int serial, int index, int count, string part, notnull array<string> outFields)
	{
		if (!m_QM_Assembler)
			m_QM_Assembler = new QM_MessageAssembler();

		string text;
		if (!m_QM_Assembler.Add(channel, serial, index, count, part, text))
			return false;

		if (QM_Message.Unpack(text, outFields))
			return true;

		QM_Log.Warn("Net", "QM_Message_Unreadable", string.Format("message %1 (channel %2, %3 characters) is not readable", serial, channel, text.Length()));
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: a complete message from the server
	protected void QM_OnOwnerMessage(int channel, notnull array<string> fields)
	{
		switch (channel)
		{
			case QM_Message.RULES:
			{
				if (fields.Count() < 1)
					return;

				if (!QM_IsLocalOnAuthority())
					QM_Log.Info("Arsenal", "QM_Rules_Received", string.Format("item rules: %1 characters", fields[0].Length()));

				QM_ClientRules.OnReceived(fields[0]);
				return;
			}
			case QM_Message.OFFER:
			{
				if (fields.Count() < 8)
					return;

				int switches = fields[7].ToInt();
				QM_ClientState.SetOffer(fields[0], fields[1], fields[2].ToInt(), fields[3] == "1", fields[4], fields[5], fields[6], (switches & 1) != 0, (switches & 2) != 0);
				return;
			}
			case QM_Message.PREVIEW:
			{
				if (fields.Count() >= 5)
					QM_LockerDialog.OnPreview(fields[0].ToInt(), fields[1], fields[2].ToInt(), fields[3], fields[4]);

				return;
			}
			case QM_Message.MANAGE_LIST:
			{
				if (fields.Count() >= 1)
					QM_LockerDialog.OnManageList(fields[0]);

				return;
			}
			case QM_Message.ARSENAL:
			{
				if (fields.Count() >= 2)
					QM_ArsenalBrowserDialog.OnAnswer(fields[0].ToInt(), fields[1]);

				return;
			}
			case QM_Message.ROLES:
			{
				if (fields.Count() >= 2)
					QM_RoleManagerDialog.OnAnswer(fields[0].ToInt(), fields[1]);

				return;
			}
			case QM_Message.QUICK_SLOTS:
			{
				if (fields.Count() >= 1)
					QM_QuickSlots.ApplyLocal(fields[0]);

				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a complete message from this player; each handler checks the player's rights itself
	protected void QM_OnServerMessage(int channel, notnull array<string> fields)
	{
		switch (channel)
		{
			case QM_Message.ASK_ARSENAL:
			{
				if (fields.Count() >= 4)
					QM_ArsenalBrowser.Handle_S(GetPlayerId(), fields[0].ToInt(), fields[1], fields[2], fields[3]);

				return;
			}
			case QM_Message.ASK_ROLES:
			{
				if (fields.Count() >= 2)
					QM_RoleManager.Handle_S(GetPlayerId(), fields[0].ToInt(), fields[1]);

				return;
			}
			case QM_Message.ASK_QUICK_SLOTS:
			{
				if (fields.Count() >= 1)
					QM_QuickSlots.OnReported(GetPlayerId(), fields[0]);

				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string QM_Bit(bool value)
	{
		if (value)
			return "1";

		return "0";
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
		int switches;
		if (menu)
			switches |= 1;
		if (faceChoice)
			switches |= 2;

		QM_SendToOwner(QM_Message.OFFER, {lockerKey, names, cooldownLeftSec.ToString(), QM_Bit(canCapture), roleName, editName, editId, switches.ToString()});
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
		QM_SendToOwner(QM_Message.PREVIEW, {slot.ToString(), name, cost.ToString(), items, appearance});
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
		QM_SendToOwner(QM_Message.MANAGE_LIST, {list});
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: a request of the arsenal browser (QM_ArsenalBrowser.Handle_S)
	void QM_RequestArsenal(int action, string factionKey, string target, string arg)
	{
		QM_SendToServer(QM_Message.ASK_ARSENAL, {action.ToString(), factionKey, target, arg});
	}

	//------------------------------------------------------------------------------------------------
	//! Server: an answer for the arsenal browser dialog
	void QM_SendArsenal(int action, string payload)
	{
		QM_SendToOwner(QM_Message.ARSENAL, {action.ToString(), payload});
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: a request of the role manager (QM_RoleManager.Handle_S)
	void QM_RequestRoles(int action, string arg)
	{
		QM_SendToServer(QM_Message.ASK_ROLES, {action.ToString(), arg});
	}

	//------------------------------------------------------------------------------------------------
	//! Server: an answer for the role manager dialog
	void QM_SendRoles(int action, string payload)
	{
		QM_SendToOwner(QM_Message.ROLES, {action.ToString(), payload});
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
		QM_SendToServer(QM_Message.ASK_QUICK_SLOTS, {QM_QuickSlots.ReadLocal()});
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends the stored quick bar of an applied loadout to the owner
	void QM_SendQuickSlots(string encoded)
	{
		QM_SendToOwner(QM_Message.QUICK_SLOTS, {encoded});
	}
}
