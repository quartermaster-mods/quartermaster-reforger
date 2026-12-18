//! Server logic of the loadout locker (design: Loadout locker and cost modes). All checks run here;
//! the client only shows what the server offered.
class QM_LockerService
{
	//! Longest loadout name a player may give at capture (QM_CaptureDialog)
	static const int NAME_MAX = 32;
	//! A second capture by the same player within this time is a repeated request, not a new loadout
	protected static const float CAPTURE_REPEAT_MS = 2000;
	//! playerId -> world time (ms) of the player's last capture
	protected static ref map<int, float> s_mLastCaptureAt;

	//! playerId -> world time (ms) from which the next loadout may be taken. Lives until the server restarts.
	protected static ref map<int, float> s_mNextAllowedAt;

	//! playerId -> ID of the loadout the player last took or captured; "Overwrite loadout" and "Delete loadout" act on it
	protected static ref map<int, string> s_mLastLoadout;

	//------------------------------------------------------------------------------------------------
	static int GetPlayerId(IEntity user)
	{
		if (!user)
			return 0;

		return GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user);
	}

	//------------------------------------------------------------------------------------------------
	static string GetFactionKey(IEntity user)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
		if (!character || !character.GetFaction())
			return string.Empty;

		return character.GetFaction().GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	//! The loadouts a player is offered, at most locker.slots: own faction only, then the locker's settings
	//! (QM_LockerComponent), then the role filter (IsOffered). The loadouts of the player's own role come first, the
	//! rest follows in file order: a player most often takes the kit of their role again, and with
	//! locker.showLoadouts "all" the other roles' kits would otherwise fill the slots. Display and take both use this
	//! list, so a hidden loadout cannot be taken either.
	//! \param locker the locker entity; null or a locker without QM_LockerComponent: unrestricted
	static int GetOffer(IEntity user, notnull array<QM_Loadout> outLoadouts, IEntity locker = null)
	{
		outLoadouts.Clear();
		int playerId = GetPlayerId(user);
		string factionKey = GetFactionKey(user);
		int maxCount = QM_Config.Get().m_iLockerSlots;

		QM_LockerComponent settings = QM_LockerComponent.Find(locker);
		if (settings && !settings.ServesFaction(factionKey))
			return 0;

		array<QM_Loadout> faction = {};
		QM_LoadoutStore.Get().GetForFaction(factionKey, int.MAX, faction);
		array<QM_Loadout> offered = {};
		foreach (QM_Loadout loadout : faction)
		{
			if (settings && !settings.OffersLoadout(loadout))
				continue;

			if (IsOffered(playerId, factionKey, loadout))
				offered.Insert(loadout);
		}

		OrderOffer(offered, QM_RoleService.GetRoleId(playerId), maxCount, outLoadouts);
		return outLoadouts.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! The loadouts made for the role first, then the rest, each in the given (file) order; at most maxCount
	static void OrderOffer(notnull array<QM_Loadout> offered, string roleId, int maxCount, notnull array<QM_Loadout> outLoadouts)
	{
		outLoadouts.Clear();
		array<QM_Loadout> others = {};
		foreach (QM_Loadout loadout : offered)
		{
			if (!roleId.IsEmpty() && !loadout.IsOpen() && loadout.IsForRole(roleId))
				outLoadouts.Insert(loadout);
			else
				others.Insert(loadout);
		}

		foreach (QM_Loadout other : others)
			outLoadouts.Insert(other);

		while (outLoadouts.Count() > maxCount)
			outLoadouts.Remove(outLoadouts.Count() - 1);
	}

	//------------------------------------------------------------------------------------------------
	//! Role filter (design: Loadout locker). Open loadouts (no "roles") and loadouts of the player's own role are
	//! always offered, the Game Master sees all. Another role's loadout needs locker.showLoadouts "all" or, for a
	//! player without a QM role, locker.rolelessSeeAll. With locker.takeAssignsRole it is also hidden while the role
	//! lock keeps the player in another role. A full role stays visible and is refused on take with a message:
	//! hiding it would shift the slot numbers whenever another player takes or leaves the role.
	static bool IsOffered(int playerId, string factionKey, notnull QM_Loadout loadout)
	{
		if (loadout.IsOpen() || QM_RuleEngine.IsArsenalExempt(playerId) || !QM_Config.Get().m_bRolesEnabled)
			return true;

		string roleId = QM_RoleService.GetRoleId(playerId);
		if (loadout.IsForRole(roleId))
			return true;

		QM_Config config = QM_Config.Get();
		bool visible = config.m_sLockerShowLoadouts == "all" || (roleId.IsEmpty() && config.m_bLockerRolelessSeeAll);
		if (!visible || !config.m_bLockerTakeAssignsRole)
			return visible;

		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return true;

		// The role lock only binds while the faction offers the locked role (QM_CanTakeRole)
		string locked = loadoutManager.QM_GetLockedRole(playerId);
		if (locked.IsEmpty() || !loadoutManager.QM_FindRoleSlot(factionKey, locked))
			return true;

		return loadout.IsForRole(locked);
	}

	//------------------------------------------------------------------------------------------------
	static int GetCooldownLeftSec(int playerId)
	{
		if (!s_mNextAllowedAt)
			return 0;

		float nextAllowedAt;
		if (!s_mNextAllowedAt.Find(playerId, nextAllowedAt))
			return 0;

		float left = nextAllowedAt - GetGame().GetWorld().GetWorldTime();
		if (left <= 0)
			return 0;

		return Math.Ceil(left / 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! capture.allowed from quartermaster.json: admin (server admins, QM_RuleEngine.IsServerAdmin), gm (players with an unlimited editor, the
	//! same check as the arsenal exemption), both, or everyone
	static bool CanCapture(int playerId)
	{
		string allowed = QM_Config.Get().m_sCaptureAllowed;
		if (allowed == "everyone")
			return true;

		bool admin = QM_RuleEngine.IsServerAdmin(playerId);
		if (allowed == "admin")
			return admin;

		bool gameMaster = QM_RuleEngine.IsGameMaster(playerId);
		if (allowed == "gm")
			return gameMaster;

		return admin || gameMaster;
	}

	//------------------------------------------------------------------------------------------------
	//! Does the locker serve this player at all? A locker of another faction serves nobody of the player's faction;
	//! a locker with roles serves only players in one of them. Capture, base kit, overwrite and delete need this;
	//! taking is filtered by GetOffer.
	static bool ServesPlayer(IEntity user, IEntity locker)
	{
		QM_LockerComponent settings = QM_LockerComponent.Find(locker);
		if (!settings)
			return true;

		if (!settings.ServesFaction(GetFactionKey(user)))
			return false;

		array<string> roles = {};
		if (settings.GetRoles(roles) == 0)
			return true;

		return roles.Contains(QM_RoleService.GetRoleId(GetPlayerId(user)));
	}

	//------------------------------------------------------------------------------------------------
	//! capture.allowed and the locker's faction and roles
	static bool CanCaptureAt(IEntity user, IEntity locker)
	{
		return CanCapture(GetPlayerId(user)) && ServesPlayer(user, locker);
	}

	//------------------------------------------------------------------------------------------------
	//! GetEditable, limited to lockers that serve the player and offer the loadout
	static QM_Loadout GetEditableAt(IEntity user, IEntity locker)
	{
		if (!ServesPlayer(user, locker))
			return null;

		QM_Loadout loadout = GetEditable(GetPlayerId(user), GetFactionKey(user));
		if (!loadout)
			return null;

		QM_LockerComponent settings = QM_LockerComponent.Find(locker);
		if (settings && !settings.OffersLoadout(loadout))
			return null;

		return loadout;
	}

	//------------------------------------------------------------------------------------------------
	static void Notify(int playerId, string key, string p1 = string.Empty, string p2 = string.Empty)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (controller)
			controller.QM_Notify(key, p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	//! Answer to QM_RequestOffer, and pushed after every spawn: the names of the offered loadouts, in slot order.
	//! \param user the player's character; null: the controlled entity (at spawn time it may not be set yet)
	//! \param locker the locker asked about; null: the offer of an unrestricted locker. The client files the
	//! answer under the locker's state key, so lockers with the same settings share one offer.
	static void SendOffer(notnull SCR_PlayerController controller, IEntity user = null, IEntity locker = null)
	{
		int playerId = controller.GetPlayerId();
		array<QM_Loadout> offer = {};
		if (!user)
			user = controller.GetControlledEntity();

		if (user)
			GetOffer(user, offer, locker);

		// Who may capture also gets the IDs: captures of one role share the name
		bool canCapture = user && CanCaptureAt(user, locker);
		string names;
		foreach (int i, QM_Loadout loadout : offer)
		{
			if (i > 0)
				names += "\n";

			names += loadout.m_sName;
			if (canCapture)
				names += "|" + loadout.m_sId;
		}

		string roleName;
		QM_Role role = QM_RoleService.GetRole(playerId);
		if (role)
			roleName = role.m_sName;

		string editName;
		string editId;
		QM_Loadout editable;
		if (user)
			editable = GetEditableAt(user, locker);

		if (editable)
		{
			editName = editable.m_sName;
			editId = editable.m_sId;
		}

		controller.QM_SendOffer(QM_LockerComponent.GetStateKey(locker), names, GetCooldownLeftSec(playerId), canCapture, roleName, editName, editId, QM_Config.Get().m_bLockerMenu, QM_Config.Get().m_bLockerFaceChoice);
	}

	//------------------------------------------------------------------------------------------------
	//! Answer to QM_RequestPreview (locker menu): the item list of one slot of the player's offer, with the cost
	static void SendPreview(notnull SCR_PlayerController controller, IEntity locker, int slot)
	{
		IEntity user = controller.GetControlledEntity();
		if (!user || !QM_Config.Get().m_bLockerMenu)
			return;

		array<QM_Loadout> offer = {};
		GetOffer(user, offer, locker);
		if (slot < 0 || slot >= offer.Count())
		{
			controller.QM_SendPreview(slot, string.Empty, -1, string.Empty, string.Empty);
			return;
		}

		QM_Loadout loadout = offer[slot];
		int cost = -1;
		if (QM_CostService.IsCharging())
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
			SCR_Faction faction;
			if (character)
				faction = SCR_Faction.Cast(character.GetFaction());

			cost = QM_CostService.GetCost(loadout, faction);
		}

		controller.QM_SendPreview(slot, loadout.m_sName, cost, QM_LoadoutItems.Encode(loadout.GetGear()), QM_LoadoutItems.EncodeAppearance(loadout.GetGear()));
	}

	//------------------------------------------------------------------------------------------------
	//! Answer to QM_RequestTake (locker menu). The action menu gets reach and the controlled character from the engine;
	//! a message does not, so both are checked here. name: the loadout the player chose; a changed offer refuses.
	//! Locker menu and "Take loadout" actions: the slot is taken only if it still holds the loadout the player saw
	//! (name, and ID if the player gets IDs); otherwise the player is told and gets the new offer
	static void TakeChecked(notnull SCR_PlayerController controller, IEntity locker, int slot, string name, string id)
	{
		int playerId = controller.GetPlayerId();
		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(controller.GetControlledEntity());
		if (!user || !locker || !QM_LockerComponent.Find(locker))
			return;

		// GetCharacterController().IsDead() as in SCR_SpawnArea.c:200
		if (user.GetCharacterController().IsDead())
			return;

		float distance = vector.Distance(user.GetOrigin(), locker.GetOrigin());
		if (distance > QM_LockerDialog.REACH_M)
		{
			QM_Log.Warn("Locker", "QM_Locker_OutOfReach", string.Format("player %1: take from %2 m away refused", playerId, distance));
			return;
		}

		array<QM_Loadout> offer = {};
		GetOffer(user, offer, locker);
		if (!OfferMatches(offer, slot, name, id))
		{
			QM_Log.Info("Locker", "QM_Locker_OfferChanged", string.Format("player %1: slot %2 no longer holds '%3' (%4), take refused, offer sent again", playerId, slot, name, id));
			Notify(playerId, "QM_Locker_NotFound");
			SendOffer(controller, user, locker);
			return;
		}

		Take(user, locker, slot);
	}

	//------------------------------------------------------------------------------------------------
	//! true if slot still holds the loadout the player saw: same name, and the same ID when the player got one
	static bool OfferMatches(notnull array<QM_Loadout> offer, int slot, string name, string id)
	{
		if (slot < 0 || slot >= offer.Count() || !offer[slot])
			return false;

		return offer[slot].m_sName == name && (id.IsEmpty() || offer[slot].m_sId == id);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends one player the offer of an unrestricted locker for the character they control now
	static void SendOfferToPlayer(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		SendOffer(controller);

		IEntity user = controller.GetControlledEntity();
		array<QM_Loadout> offer = {};
		if (user)
			GetOffer(user, offer);

		QM_Log.Info("Locker", "QM_Locker_OfferSent", string.Format("player %1 (role '%2', faction '%3'): %4 loadouts at unrestricted lockers", playerId, QM_RoleService.GetRoleId(playerId), GetFactionKey(user), offer.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends every connected player a fresh offer, after loadouts.json or a locker's settings changed.
	//! Slot n is the n-th offered loadout, so an old offer would show and take the wrong loadout. The client drops
	//! its offers of restricted lockers on this and asks again when it looks at one.
	static void PushOffers()
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
			if (controller)
				SendOffer(controller);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The loadout "Overwrite loadout" and "Delete loadout" act on: the one the player last took or captured, if the
	//! player may capture, it still exists and belongs to the player's faction. \return null otherwise
	static QM_Loadout GetEditable(int playerId, string factionKey)
	{
		if (!s_mLastLoadout || !CanCapture(playerId))
			return null;

		string id;
		if (!s_mLastLoadout.Find(playerId, id))
			return null;

		QM_Loadout loadout = QM_LoadoutStore.Get().Find(id);
		if (!loadout || !loadout.IsForFaction(factionKey))
			return null;

		return loadout;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RememberLoadout(int playerId, string id)
	{
		if (!s_mLastLoadout)
			s_mLastLoadout = new map<int, string>();

		s_mLastLoadout.Set(playerId, id);
	}

	//! Skipped item names in a player notice; the rest is counted with "…" (the server log has all)
	static const int MAX_SKIPPED_NAMES = 3;

	//------------------------------------------------------------------------------------------------
	//! Second notice argument "<role>|<count>|<names>"; QM_ClientState.OnNotify splits it (item names hold no "|")
	protected static string SkippedNotice(string roleName, int count, string names)
	{
		if (count == 0)
			return roleName;

		return roleName + "|" + count.ToString() + "|" + names;
	}

	//------------------------------------------------------------------------------------------------
	//! Applies the loadout in the given slot of the user's offer
	static void Take(IEntity user, IEntity locker, int slot)
	{
		int playerId = GetPlayerId(user);
		if (playerId <= 0)
			return;

		array<QM_Loadout> offer = {};
		GetOffer(user, offer, locker);
		if (slot < 0 || slot >= offer.Count())
		{
			Notify(playerId, "QM_Locker_NotFound");
			return;
		}

		QM_Loadout loadout = offer[slot];

		int cooldownLeft = GetCooldownLeftSec(playerId);
		if (cooldownLeft > 0)
		{
			Notify(playerId, "QM_Locker_Cooldown", cooldownLeft.ToString());
			return;
		}

		// locker.takeAssignsRole: another role's loadout brings its role; checked before anything is paid
		QM_RoleSlotLoadout newRole;
		// A Game Master is exempt only with arsenal.gmSeesAll, as for the arsenal (Ben, 10 December 2026)
		if (QM_Config.Get().m_bLockerTakeAssignsRole && QM_Config.Get().m_bRolesEnabled && !QM_RuleEngine.IsArsenalExempt(playerId))
		{
			string reason;
			int pick = QM_RoleService.PickRoleForLoadout(playerId, GetFactionKey(user), loadout, newRole, reason, true);
			if (pick == QM_RoleService.PICK_FULL || pick == QM_RoleService.PICK_LOCKED)
			{
				QM_Log.Info("Locker", "QM_Locker_RoleRefused", string.Format("player %1, loadout %2: %3", playerId, loadout.m_sId, reason));
				if (pick == QM_RoleService.PICK_LOCKED)
					Notify(playerId, "QM_Locker_RoleLocked");
				else
					Notify(playerId, "QM_Locker_RoleFull");

				return;
			}
		}

		int paid;
		if (!PayCost(user, locker, loadout, playerId, paid))
			return;

		string report;
		// Lenient unless locker.strictApply (Ben, 11 December 2026): what cannot be put on is skipped and named
		bool lenient = !QM_Config.Get().m_bLockerStrictApply;
		string takerFaction;
		SCR_Faction takerScrFaction = QM_RuleEngine.FactionOf(user);
		if (takerScrFaction)
			takerFaction = takerScrFaction.GetFactionKey();

		bool applied = QM_LoadoutApplier.ApplyModel(user, loadout.GetGear(), loadout.FactionFor(takerFaction), report, playerId, lenient);
		if (!applied)
		{
			QM_Log.Warn("Locker", "QM_Locker_ApplyFailed", string.Format("player %1, loadout %2: %3", playerId, loadout.m_sId, report));
			// Only if the player kept nothing of the new loadout, so a failure can never give free gear
			if (QM_LoadoutApplier.WasGearUnchanged())
				RefundCost(user, locker, loadout, playerId, paid);
			else if (paid > 0)
				QM_Log.Warn("Cost", "QM_Cost_NotRefunded", string.Format("player %1, loadout %2: %3 supplies kept, the previous gear could not be restored completely", playerId, loadout.m_sId, paid));
			QM_Api.GetOnLoadoutApplied().Invoke(playerId, loadout.m_sId, false);
			// The Game Master also gets the reason (Ben, 10 December 2026: "cannot be taken" alone did not help)
			if (QM_RuleEngine.IsGameMaster(playerId))
			{
				string reasonKey, reasonArg;
				QM_LoadoutApplier.GetReason(reasonKey, reasonArg);
				// A missing item by its name from loadouts.json "itemNames" instead of its GUID
				if (reasonKey == "QM_Apply_ItemMissing")
				{
					// Without a stored name a GUID helps nobody (Ben, 10 December 2026): the notice then names no item,
					// the GUID stays in the server log
					string itemName = loadout.NameOf(QM_LoadoutApplier.ToGuid(reasonArg));
					if (!itemName.IsEmpty())
						reasonArg = itemName;
					else
						reasonKey = "QM_Apply_ItemMissingUnnamed";
				}
				Notify(playerId, reasonKey, reasonArg, loadout.m_sName);
			}
			else
				Notify(playerId, "QM_Locker_ApplyFailed");
			return;
		}

		// Skipped items by their name from loadouts.json "itemNames": the applier only knows the GUID of an item no
		// loaded mod provides (Ben, 11 December 2026). Joined with +, the list grows with the loadout (rule 11)
		array<ResourceName> skippedItems = {};
		QM_LoadoutWriter.GetSkippedItems(skippedItems);
		string skippedNames;
		foreach (int i, ResourceName skippedItem : skippedItems)
		{
			string guid = QM_LoadoutApplier.ToGuid(skippedItem);
			string itemName = loadout.NameOf(guid);
			if (itemName.IsEmpty())
				itemName = QM_LoadoutModel.NameOf(skippedItem);
			else
				report.Replace("{" + guid + "}", itemName + " {" + guid + "}");

			if (i < MAX_SKIPPED_NAMES)
			{
				if (!skippedNames.IsEmpty())
					skippedNames += ", ";
				skippedNames += itemName;
			}
		}

		if (skippedItems.Count() > MAX_SKIPPED_NAMES)
			skippedNames += ", ...";

		QM_Log.Info("Locker", "QM_Locker_Applied", "player " + playerId.ToString() + ", loadout " + loadout.m_sId + ": " + report);

		QM_QuickSlots.SendAfterApply(playerId, loadout.m_aQuickSlots);
		RememberLoadout(playerId, loadout.m_sId);
		QM_Api.GetOnLoadoutApplied().Invoke(playerId, loadout.m_sId, true);

		int cooldownSec = loadout.m_iCooldownSec;
		if (cooldownSec < 0)
			cooldownSec = QM_Config.Get().m_iLockerCooldownSec;

		if (cooldownSec > 0)
		{
			if (!s_mNextAllowedAt)
				s_mNextAllowedAt = new map<int, float>();

			s_mNextAllowedAt.Set(playerId, GetGame().GetWorld().GetWorldTime() + cooldownSec * 1000);
		}

		// After the kit, so a failed apply never changes the role
		if (newRole && QM_RoleService.AssignRole_S(playerId, user, newRole))
		{
			// The client shows QM_Locker_Applied, QM_Locker_RoleNow and the skipped items on separate lines
			Notify(playerId, "QM_Locker_AppliedRole", loadout.m_sName, SkippedNotice(newRole.GetLoadoutName(), skippedItems.Count(), skippedNames));
			return;
		}

		// One notice: a second one right after would replace the first on the player's screen (test 11 December 2026)
		if (skippedItems.IsEmpty())
			Notify(playerId, "QM_Locker_Applied", loadout.m_sName);
		else
			Notify(playerId, "QM_Locker_AppliedSkipped", loadout.m_sName, SkippedNotice(string.Empty, skippedItems.Count(), skippedNames));
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the loadout must not be applied (the player was notified)
	//! \param[out] paid supplies taken, 0 if free
	protected static bool PayCost(IEntity user, IEntity locker, QM_Loadout loadout, int playerId, out int paid)
	{
		paid = 0;
		if (!QM_CostService.IsCharging())
			return true;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
		SCR_Faction faction;
		if (character)
			faction = SCR_Faction.Cast(character.GetFaction());

		int cost = QM_CostService.GetCost(loadout, faction);
		if (cost <= 0)
			return true;

		int needed;
		int available;
		if (QM_CostService.TryPay(locker, faction, cost, needed, available))
		{
			QM_Log.Info("Cost", "QM_Cost_Paid", string.Format("player %1, loadout %2: %3 supplies (mode %4, locker at %5, %6)", playerId, loadout.m_sId, needed, QM_Config.Get().m_sCostMode, locker.GetOrigin(), QM_CostService.DescribeStock(QM_CostService.FindStock(locker, faction), locker, faction)));
			paid = needed;
			return true;
		}

		if (available < 0)
		{
			QM_Log.Info("Cost", "QM_Cost_NoStock", string.Format("player %1, loadout %2: the locker is not in a base of the player's faction and has no own stock", playerId, loadout.m_sId));
			Notify(playerId, "QM_Cost_NoStock");
			return false;
		}

		QM_Log.Info("Cost", "QM_Cost_NotEnoughSupplies", string.Format("player %1, loadout %2: %3 needed, %4 available (mode %5, %6)", playerId, loadout.m_sId, needed, available, QM_Config.Get().m_sCostMode, QM_CostService.DescribeStock(QM_CostService.FindStock(locker, faction), locker, faction)));
		Notify(playerId, "QM_Cost_NotEnoughSupplies", needed.ToString(), available.ToString());
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A paid loadout that could not be applied costs nothing: the supplies go back to the stock
	protected static void RefundCost(IEntity user, IEntity locker, QM_Loadout loadout, int playerId, int paid)
	{
		if (paid <= 0)
			return;

		Faction faction;
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
		if (character)
			faction = character.GetFaction();

		if (QM_CostService.Refund(locker, faction, paid))
			QM_Log.Info("Cost", "QM_Cost_Refunded", string.Format("player %1, loadout %2: %3 supplies back, the loadout was not applied", playerId, loadout.m_sId, paid));
		else
			QM_Log.Warn("Cost", "QM_Cost_RefundFailed", string.Format("player %1, loadout %2: %3 supplies could not be given back", playerId, loadout.m_sId, paid));
	}

	//------------------------------------------------------------------------------------------------
	//! Saves the user's current gear as a new loadout of the user's faction, under the name the player typed
	//! (QM_CaptureDialog). The name is trimmed to NAME_MAX characters; an empty name saves nothing.
	static void Capture(IEntity user, IEntity locker, string name, string roleChoice = string.Empty, string factionChoice = string.Empty)
	{
		int playerId = GetPlayerId(user);
		if (playerId <= 0)
			return;

		if (!CanCaptureAt(user, locker))
		{
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		string data = QM_LoadoutApplier.Capture(user);
		string factionKey = GetFactionKey(user);
		if (data.IsEmpty() || factionKey.IsEmpty())
		{
			QM_Log.Warn("Capture", "QM_Capture_Failed", string.Format("player %1: could not read the gear", playerId));
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		name = CleanName(name);
		if (name.IsEmpty())
		{
			Notify(playerId, "QM_Capture_NameEmpty");
			return;
		}

		float now = GetGame().GetWorld().GetWorldTime();
		if (!s_mLastCaptureAt)
			s_mLastCaptureAt = new map<int, float>();

		float last;
		if (s_mLastCaptureAt.Find(playerId, last) && now - last < CAPTURE_REPEAT_MS)
		{
			QM_Log.Info("Capture", "QM_Capture_Repeated", string.Format("player %1: second capture of '%2' within %3 ms ignored", playerId, name, CAPTURE_REPEAT_MS));
			return;
		}

		s_mLastCaptureAt.Set(playerId, now);

		// The capturing player picks the roles the loadout is for (design: Arsenal rights, Loadouts; Ben's captures as SL
		// on 10 December 2026 made every loadout an SL loadout). Empty: the player's own QM role, as before; "*": every
		// role; a list of role IDs (RolesFor).
		array<string> roles = {};
		RolesFor(QM_RoleService.GetRoleId(playerId), roleChoice, roles);
		string roleId = Join(roles);

		string factions = FactionsFor(factionKey, factionChoice);
		QM_Loadout loadout = QM_LoadoutStore.Get().Add(name, factions, SCR_ResourceNameUtils.GetPrefabName(user), data, roles);
		if (!loadout)
		{
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		QM_Log.Info("Capture", "QM_Capture_Saved", string.Format("player %1 saved '%2' as %3 (factions: %4, roles: %5)", playerId, loadout.m_sName, loadout.m_sId, factions, roleId));
		QM_QuickSlots.Request(playerId, "loadout:" + loadout.m_sId);
		RememberLoadout(playerId, loadout.m_sId);
		Notify(playerId, "QM_Capture_Saved", loadout.m_sName);

		// Saved, but the locker's slots are full: say so, so the admin can sort loadouts.json
		array<QM_Loadout> offer = {};
		GetOffer(user, offer, locker);
		if (!offer.Contains(loadout))
		{
			int maxCount = QM_Config.Get().m_iLockerSlots;
			QM_Log.Warn("Capture", "QM_Capture_NotOffered", string.Format("player %1: '%2' (%3) is saved but not offered at this locker: it shows %4 loadouts (locker.slots), remove older ones from loadouts.json or set locker.showLoadouts to role", playerId, loadout.m_sName, loadout.m_sId, maxCount));
			Notify(playerId, "QM_Capture_NotOffered", maxCount.ToString());
		}
		PushOffers();
	}

	//------------------------------------------------------------------------------------------------
	//! The roles of a new loadout from the capture dialog's choice (Ben, 18 December 2026): "*" every role (no roles),
	//! "id1, id2" the QM roles named (unknown IDs dropped; none left: the own role), empty the own role
	static void RolesFor(string ownRoleId, string choice, notnull array<string> outRoles)
	{
		outRoles.Clear();
		if (choice == QM_RoleStore.ANY_FACTION)
			return;

		array<string> ids = {};
		choice.Split(",", ids, true);
		foreach (string id : ids)
		{
			id = id.Trim();
			if (!id.IsEmpty() && !outRoles.Contains(id) && QM_RoleService.FindRole(id))
				outRoles.Insert(id);
		}

		if (outRoles.IsEmpty() && !ownRoleId.IsEmpty())
			outRoles.Insert(ownRoleId);
	}

	//------------------------------------------------------------------------------------------------
	protected static string Join(notnull array<string> values)
	{
		string text;
		foreach (string value : values)
		{
			if (!text.IsEmpty())
				text += ", ";

			text += value;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! The "faction" of a new loadout from the capture dialog's choice (Ben, 18 December 2026): "*" every faction, a
	//! comma list of existing faction keys with the own one first, anything else the own faction
	static string FactionsFor(string ownKey, string choice)
	{
		if (choice == QM_RoleStore.ANY_FACTION)
			return choice;

		FactionManager factionManager = GetGame().GetFactionManager();
		if (choice.IsEmpty() || !factionManager)
			return ownKey;

		string factions = ownKey;
		array<string> keys = {};
		choice.Split(",", keys, true);
		foreach (string key : keys)
		{
			key = key.Trim();
			if (key != ownKey && factionManager.GetFactionByKey(key) && !factions.Contains(", " + key))
				factions += ", " + key;
		}

		return factions;
	}

	//------------------------------------------------------------------------------------------------
	//! A loadout name as typed: line breaks and the separators of the offer and slot tables become spaces,
	//! whitespace is trimmed and the name cut to NAME_MAX characters
	static string CleanName(string name)
	{
		name.Replace("\n", " ");
		name.Replace("\r", " ");
		name.Replace("\t", " ");
		name.Replace("|", " ");
		name = name.Trim();
		if (name.Length() > NAME_MAX)
			name = name.Substring(0, NAME_MAX).Trim();

		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the gear of the loadout the user last took or captured with the user's current gear.
	//! Name, roles and cooldown stay; the quick bar is asked for again.
	static void Overwrite(IEntity user, IEntity locker = null)
	{
		int playerId = GetPlayerId(user);
		if (playerId <= 0)
			return;

		QM_Loadout loadout = GetEditableAt(user, locker);
		if (!loadout)
		{
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		string data = QM_LoadoutApplier.Capture(user);
		if (data.IsEmpty() || !QM_LoadoutStore.Get().Replace(loadout.m_sId, SCR_ResourceNameUtils.GetPrefabName(user), data))
		{
			QM_Log.Warn("Capture", "QM_Capture_Failed", string.Format("player %1: could not overwrite %2", playerId, loadout.m_sId));
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		QM_Log.Info("Capture", "QM_Loadout_Overwritten", string.Format("player %1 overwrote %2 ('%3')", playerId, loadout.m_sId, loadout.m_sName));
		QM_QuickSlots.Request(playerId, "loadout:" + loadout.m_sId);
		Notify(playerId, "QM_Loadout_Overwritten", loadout.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! Removes the loadout the user last took or captured from loadouts.json
	static void Delete(IEntity user, IEntity locker = null)
	{
		int playerId = GetPlayerId(user);
		if (playerId <= 0)
			return;

		QM_Loadout loadout = GetEditableAt(user, locker);
		if (!loadout)
		{
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		string id = loadout.m_sId;
		string name = loadout.m_sName;
		if (!QM_LoadoutStore.Get().Remove(id))
		{
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		QM_Log.Info("Capture", "QM_Loadout_Deleted", string.Format("player %1 deleted %2 ('%3')", playerId, id, name));
		Notify(playerId, "QM_Loadout_Deleted", name);
		PushOffers();
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management in the locker menu (design: Loadout management, 1.9.1). Answer to QM_RequestManage: checks
	//! the capture right at this locker, reach and the loadout's faction, applies the action, writes loadouts.json,
	//! pushes fresh offers to every player and sends the admin the new list.
	static void Manage(notnull SCR_PlayerController controller, IEntity locker, int action, string id, string text)
	{
		int playerId = controller.GetPlayerId();
		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(controller.GetControlledEntity());
		if (!QM_Config.Get().m_bLockerMenu || !user || !locker || user.GetCharacterController().IsDead())
			return;

		if (vector.Distance(user.GetOrigin(), locker.GetOrigin()) > QM_LockerDialog.REACH_M || !CanCaptureAt(user, locker))
		{
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		string factionKey = GetFactionKey(user);
		array<QM_Loadout> list = {};
		QM_LoadoutStore store = QM_LoadoutStore.Get();
		if (action == QM_LockerDialog.MANAGE_PREVIEW)
		{
			store.GetForFaction(factionKey, int.MAX, list, true);
			int index = text.ToInt();
			if (index >= 0 && index < list.Count() && list[index].m_sId == id)
				controller.QM_SendPreview(QM_LockerDialog.MANAGE_SLOT_BASE + index, list[index].m_sName, -1, QM_LoadoutItems.Encode(list[index].GetGear()), QM_LoadoutItems.EncodeAppearance(list[index].GetGear()));
			else
				controller.QM_SendPreview(QM_LockerDialog.MANAGE_SLOT_BASE + index, string.Empty, -1, string.Empty, string.Empty);

			return;
		}

		if (action != QM_LockerDialog.MANAGE_LIST)
		{
			QM_Loadout loadout = store.Find(id);
			if (!loadout || !loadout.IsForFaction(factionKey))
			{
				Notify(playerId, "QM_Locker_NotFound");
				SendManageList(controller, factionKey);
				return;
			}

			string name = loadout.m_sName;
			bool done;
			string what;
			switch (action)
			{
				case QM_LockerDialog.MANAGE_UP: done = store.Move(id, -1); what = "moved up"; break;
				case QM_LockerDialog.MANAGE_DOWN: done = store.Move(id, 1); what = "moved down"; break;
				case QM_LockerDialog.MANAGE_ACTIVE:
				{
					done = store.SetActive(id, !loadout.m_bActive);
					if (loadout.m_bActive)
						what = "switched on";
					else
						what = "switched off";

					break;
				}
				case QM_LockerDialog.MANAGE_ROLE:
				{
					string newRole = NextRole(loadout, factionKey);
					array<string> roles = {};
					if (!newRole.IsEmpty())
						roles.Insert(newRole);

					done = store.SetRoles(id, roles);
					what = string.Format("now for role '%1'", newRole);
					break;
				}
				case QM_LockerDialog.MANAGE_RENAME:
				{
					string newName = CleanName(text);
					done = store.Rename(id, newName);
					what = string.Format("renamed to '%1'", newName);
					break;
				}
				case QM_LockerDialog.MANAGE_DELETE:
				{
					done = store.Remove(id);
					what = "deleted";
					if (done)
						Notify(playerId, "QM_Loadout_Deleted", name);

					break;
				}
			}

			if (done)
			{
				QM_Log.Info("Capture", "QM_Loadout_Managed", string.Format("player %1: %2 ('%3') %4", playerId, id, name, what));
				PushOffers();
			}
		}

		SendManageList(controller, factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! The role after the loadout's current one: open (no role), then every role of roles.json for the faction
	//! (faction "*" or factionKey), in file order, then open again
	protected static string NextRole(notnull QM_Loadout loadout, string factionKey)
	{
		array<string> order = {string.Empty};
		foreach (QM_Role role : QM_RoleStore.Get().GetRoles())
		{
			if ((role.m_sFaction == QM_RoleStore.ANY_FACTION || role.m_sFaction == factionKey) && !order.Contains(role.m_sId))
				order.Insert(role.m_sId);
		}

		string current;
		if (!loadout.m_aRoles.IsEmpty())
			current = loadout.m_aRoles[0];

		int index = order.Find(current);
		return order[(index + 1) % order.Count()];
	}

	//------------------------------------------------------------------------------------------------
	//! Display name of a role (string key), empty if the loadout is open or the role is unknown
	protected static string RoleNameOf(notnull QM_Loadout loadout)
	{
		if (loadout.m_aRoles.IsEmpty())
			return string.Empty;

		string id = loadout.m_aRoles[0];
		foreach (QM_Role role : QM_RoleStore.Get().GetRoles())
		{
			if (role.m_sId == id)
				return role.m_sName;
		}

		return id;
	}

	//------------------------------------------------------------------------------------------------
	//! Every loadout of the faction, inactive ones included, one per line: "id|1 or 0|name|role name"
	protected static void SendManageList(notnull SCR_PlayerController controller, string factionKey)
	{
		array<QM_Loadout> list = {};
		QM_LoadoutStore.Get().GetForFaction(factionKey, int.MAX, list, true);
		string encoded;
		foreach (int i, QM_Loadout loadout : list)
		{
			if (i > 0)
				encoded += "\n";

			string active = "0";
			if (loadout.m_bActive)
				active = "1";

			// A loadout for several factions shows them, so the admin sees that a change reaches the others too
			string shownName = loadout.m_sName;
			if (loadout.m_sFaction != factionKey)
				shownName += "  (" + loadout.m_sFaction + ")";

			encoded += loadout.m_sId + "|" + active + "|" + shownName + "|" + RoleNameOf(loadout);
		}

		controller.QM_SendManageList(encoded);
	}

	//------------------------------------------------------------------------------------------------
	//! Saves the user's current gear as the base kit of the user's role for the user's faction (roles.json)
	static void CaptureBaseKit(IEntity user, IEntity locker = null)
	{
		int playerId = GetPlayerId(user);
		if (playerId <= 0)
			return;

		if (!CanCaptureAt(user, locker))
		{
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		QM_Role role = QM_RoleService.GetRole(playerId);
		if (!role)
		{
			Notify(playerId, "QM_BaseKit_NoRole");
			return;
		}

		string data = QM_LoadoutApplier.Capture(user);
		string factionKey = GetFactionKey(user);
		if (data.IsEmpty() || factionKey.IsEmpty())
		{
			QM_Log.Warn("Capture", "QM_Capture_Failed", string.Format("player %1: could not read the gear", playerId));
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		// Only a kit source that can store kits takes them (QM's own does; another source owns its kits itself)
		QM_KitProvider kits = QM_SourceRegistry.GetKits();
		if (!kits || !kits.CanStoreBaseKits())
		{
			QM_Log.Warn("Capture", "QM_Capture_NotAllowed", string.Format("player %1: the kit source '%2' does not take base kits from the locker", playerId, QM_SourceRegistry.GetSourceId(QM_SourceRegistry.SUBSYSTEM_KITS)));
			Notify(playerId, "QM_Capture_NotAllowed");
			return;
		}

		ResourceName prefab = SCR_ResourceNameUtils.GetPrefabName(user);
		if (!kits.StoreBaseKit(role, factionKey, prefab, data))
		{
			Notify(playerId, "QM_Capture_Failed");
			return;
		}

		// The quick bar is stored next to QM's own kits only
		if (QM_SourceRegistry.GetSourceId(QM_SourceRegistry.SUBSYSTEM_KITS) == QM_SourceRegistry.OWN)
			QM_QuickSlots.Request(playerId, string.Format("basekit:%1:%2", role.m_sId, factionKey));
		QM_Log.Info("Capture", "QM_BaseKit_Saved", string.Format("player %1 saved the base kit of role %2 for %3 (%4)", playerId, role.m_sId, factionKey, FilePath.StripPath(prefab)));
		Notify(playerId, "QM_BaseKit_Saved", role.m_sName);
	}
}
