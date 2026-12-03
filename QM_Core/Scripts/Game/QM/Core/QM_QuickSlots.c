//! Quick bar of a loadout (design: Roles, spawn and restart, "quick bar"). The vanilla loadout string does not keep it
//! (SCR_PlayerArsenalLoadout.c:200-330 stores slots, labels and the active weapon only), and the quick bar lives on
//! the owner's machine: SCR_CharacterInventoryStorageComponent fills it in InitAsPlayer for the controlled character
//! (SCR_CharacterInventoryStorageComponent.c:1341, 1374) and has no RPC for it. So the owner reports its quick bar
//! when a loadout is captured, QM stores it next to the string, and after an applied loadout the server sends it back
//! and the owner puts matching items into the slots (StoreItemToQuickSlot, line 378, as vanilla persistence does in
//! SCR_CharacterQuickBarSerializer.c). Slots 1-4 follow the weapon slots (SCR_InventoryMenuUI.c:395) and are skipped.
class QM_QuickSlots
{
	//! First quick slot that is not bound to a weapon slot (0-based)
	static const int FIRST_FREE_SLOT = 4;

	//! Wait after the loadout was applied before the owner is told, so the new items have replicated
	protected static const int SEND_DELAY_MS = 1500;

	//! Server: what each player's pending quick bar report is for ("loadout:<id>" or "basekit:<roleId>:<faction>")
	protected static ref map<int, string> s_mPending;

	//------------------------------------------------------------------------------------------------
	//! Server, after a capture: asks the owner for its quick bar
	static void Request(int playerId, string target)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		if (!s_mPending)
			s_mPending = new map<int, string>();

		s_mPending.Set(playerId, target);
		controller.QM_AskQuickSlots();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the owner's answer; only accepted for a pending request of this player
	static void OnReported(int playerId, string encoded)
	{
		string target;
		if (!s_mPending || !s_mPending.Find(playerId, target))
			return;

		s_mPending.Remove(playerId);

		array<string> slots = {};
		Decode(encoded, slots);

		bool stored;
		if (target.StartsWith("loadout:"))
		{
			stored = QM_LoadoutStore.Get().SetQuickSlots(target.Substring(8, target.Length() - 8), slots);
		}
		else if (target.StartsWith("basekit:"))
		{
			array<string> parts = {};
			target.Split(":", parts, false);
			if (parts.Count() == 3)
			{
				QM_Role role = QM_RoleStore.Get().Find(parts[1]);
				if (role)
				{
					QM_BaseKitEntry entry = role.FindBaseKit(parts[2]);
					if (entry && entry.m_sFaction == parts[2])
					{
						entry.m_aQuickSlots.Copy(slots);
						stored = QM_RoleStore.Get().Save();
					}
				}
			}
		}

		if (stored)
			QM_Log.Info("Capture", "QM_QuickSlots_Saved", string.Format("player %1, %2: %3", playerId, target, Describe(slots)));
		else
			QM_Log.Warn("Capture", "QM_QuickSlots_Failed", string.Format("player %1, %2: quick bar not stored", playerId, target));
	}

	//------------------------------------------------------------------------------------------------
	//! Server, after an applied loadout: sends the stored quick bar to the owner. Empty list: vanilla keeps its own.
	static void SendAfterApply(int playerId, notnull array<string> slots)
	{
		if (playerId <= 0 || !HasEntries(slots))
			return;

		GetGame().GetCallqueue().CallLater(Send, SEND_DELAY_MS, false, playerId, Encode(slots));
	}

	//------------------------------------------------------------------------------------------------
	protected static void Send(int playerId, string encoded)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (controller)
			controller.QM_SendQuickSlots(encoded);
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: the prefabs in the local character's free quick slots, one line per slot (empty line: no item)
	static string ReadLocal()
	{
		SCR_CharacterInventoryStorageComponent storage = GetLocalStorage();
		if (!storage)
			return string.Empty;

		array<string> slots = {};
		int count = storage.GetQuickSlotItems().Count();
		for (int i = 0; i < count; i++)
		{
			string prefab;
			IEntity item = storage.GetItemFromQuickSlot(i);
			if (i >= FIRST_FREE_SLOT && item)
				prefab = SCR_ResourceNameUtils.GetPrefabName(item);

			slots.Insert(prefab);
		}

		return Encode(slots);
	}

	//------------------------------------------------------------------------------------------------
	//! Owner: puts an item of each listed prefab into its slot; items already placed are not used twice
	static void ApplyLocal(string encoded)
	{
		SCR_CharacterInventoryStorageComponent storage = GetLocalStorage();
		if (!storage)
			return;

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(SCR_PlayerController.GetLocalControlledEntity().FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return;

		array<string> slots = {};
		Decode(encoded, slots);

		array<IEntity> items = {};
		manager.GetItems(items);
		set<IEntity> used = new set<IEntity>();

		int count = Math.Min(slots.Count(), storage.GetQuickSlotItems().Count());
		for (int i = FIRST_FREE_SLOT; i < count; i++)
		{
			if (slots[i].IsEmpty())
				continue;

			foreach (IEntity item : items)
			{
				if (!item || used.Contains(item) || SCR_ResourceNameUtils.GetPrefabName(item) != slots[i])
					continue;

				storage.StoreItemToQuickSlot(item, i, true);
				used.Insert(item);
				break;
			}
		}

		if (SCR_WeaponSwitchingBaseUI.s_bOpened)
			SCR_WeaponSwitchingBaseUI.RefreshQuickSlots();
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_CharacterInventoryStorageComponent GetLocalStorage()
	{
		IEntity character = SCR_PlayerController.GetLocalControlledEntity();
		if (!character)
			return null;

		return SCR_CharacterInventoryStorageComponent.Cast(character.FindComponent(SCR_CharacterInventoryStorageComponent));
	}

	//------------------------------------------------------------------------------------------------
	static bool HasEntries(notnull array<string> slots)
	{
		foreach (string prefab : slots)
		{
			if (!prefab.IsEmpty())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string Encode(notnull array<string> slots)
	{
		string text;
		foreach (int i, string prefab : slots)
		{
			if (i > 0)
				text += "\n";

			text += prefab;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	static void Decode(string text, notnull array<string> slots)
	{
		slots.Clear();
		if (!text.IsEmpty())
			text.Split("\n", slots, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static string Describe(notnull array<string> slots)
	{
		string text;
		foreach (int i, string prefab : slots)
		{
			if (prefab.IsEmpty())
				continue;

			text += string.Format(" %1=%2", i + 1, FilePath.StripPath(prefab));
		}

		if (text.IsEmpty())
			return "no items in slots 5-10";

		return text.Trim();
	}
}
