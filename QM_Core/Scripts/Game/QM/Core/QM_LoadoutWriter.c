//! Applies a loadout string to a character. Same steps as the vanilla SCR_PlayerArsenalLoadout.ApplyLoadoutString
//! (SCR_PlayerArsenalLoadout.c:383-591), rebuilt from public calls so QM can name the step that fails:
//! vanilla only returns false, after it may already have replaced part of the gear.

//! A weapon slot that refused its item during an Apply; the item went into the inventory
class QM_RefusedSlot
{
	InventoryStorageManagerComponent m_Manager;
	BaseInventoryStorageComponent m_Storage;
	int m_iSlot;
	ResourceName m_sPrefab;
}

class QM_LoadoutWriter
{
	//! Delay before an item a weapon slot refused is put in again (the weapon has finished its reload or switch)
	protected static const int RETRY_REFUSED_MS = 2000;

	//! For the running Apply: weapon slots that refused their item
	protected static ref array<ref QM_RefusedSlot> s_aRefused;

	//! Refused slots waiting for their retry, by ticket
	protected static ref map<int, ref array<ref QM_RefusedSlot>> s_mRetries;
	protected static int s_iNextTicket;

	//! For the running Apply: replace partly used magazines although their prefab already matches
	protected static bool s_bRefillMagazines;

	//! For the running Apply: items a weapon slot refused that went into the inventory instead
	protected static string s_sNotes;

	//! For the running Apply: readable reason of a failure for the Game Master (string key and argument)
	protected static string s_sReasonKey;
	protected static string s_sReasonArg;

	//------------------------------------------------------------------------------------------------
	//! \param[out] failure path and reason of the first failed step, empty on success
	//! \param refillMagazines a magazine whose prefab already matches stays in place, as in vanilla; true replaces it
	//! with a full one if it is partly used (a new loadout). Off when the previous gear is put back, so a failed
	//! apply never refills anything.
	//! Readable reason of the last failed Apply: a QM string key and its argument
	static void GetReason(out string key, out string arg)
	{
		key = s_sReasonKey;
		arg = s_sReasonArg;
	}

	//------------------------------------------------------------------------------------------------
	static bool Apply(notnull IEntity owner, notnull LoadContext context, out string failure, bool refillMagazines = false)
	{
		s_bRefillMagazines = refillMagazines;
		s_sNotes = string.Empty;
		s_sReasonKey = "QM_Apply_Technical";
		s_sReasonArg = string.Empty;
		s_aRefused = {};
		if (!context.StartObject(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_KEY))
		{
			failure = "no arsenalLoadout object";
			return false;
		}

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(owner.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
		{
			failure = "character has no InventoryStorageManagerComponent";
			return false;
		}

		if (!ApplyEntity(owner, context, manager, null, -1, "character", failure))
			return false;

		if (!ApplyCharacterData(owner, context))
		{
			failure = "character data (labels, active weapon) not readable";
			return false;
		}

		if (!context.EndObject())
			return false;

		ScheduleRetry();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ScheduleRetry()
	{
		if (!s_aRefused || s_aRefused.IsEmpty())
			return;

		if (!s_mRetries)
			s_mRetries = new map<int, ref array<ref QM_RefusedSlot>>();

		s_iNextTicket++;
		s_mRetries.Insert(s_iNextTicket, s_aRefused);
		s_aRefused = null;
		GetGame().GetCallqueue().CallLater(RetryRefused, RETRY_REFUSED_MS, false, s_iNextTicket);
		QM_Log.Info("Locker", "QM_Locker_RefusedRetry", string.Format("ticket %1: %2 item(s) scheduled", s_iNextTicket, s_mRetries.Get(s_iNextTicket).Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Puts items a weapon slot refused into that slot now, if it is still empty
	//! (TryMoveItemToStorage, InventoryStorageManagerComponent.c:34). Otherwise they stay in the inventory.
	protected static void RetryRefused(int ticket)
	{
		array<ref QM_RefusedSlot> refused;
		if (!s_mRetries || !s_mRetries.Take(ticket, refused))
		{
			QM_Log.Warn("Locker", "QM_Locker_RefusedRetry", string.Format("ticket %1 not found", ticket));
			return;
		}

		foreach (QM_RefusedSlot entry : refused)
		{
			string name = FilePath.StripPath(entry.m_sPrefab);
			if (!entry.m_Manager || !entry.m_Storage)
			{
				QM_Log.Info("Locker", "QM_Locker_RefusedRetry", string.Format("%1: character or weapon gone (manager %2, storage %3)", name, entry.m_Manager, entry.m_Storage));
				continue;
			}

			IEntity occupant = entry.m_Storage.Get(entry.m_iSlot);
			if (occupant)
			{
				QM_Log.Info("Locker", "QM_Locker_RefusedRetry", string.Format("%1: weapon slot already holds %2, item stays in the inventory", name, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(occupant))));
				continue;
			}

			IEntity item = FindLooseItem(entry.m_Manager, entry.m_sPrefab);
			if (!item)
			{
				QM_Log.Info("Locker", "QM_Locker_RefusedRetry", string.Format("%1: not found in the inventory any more", name));
				continue;
			}

			bool moved = entry.m_Manager.TryMoveItemToStorage(item, entry.m_Storage, entry.m_iSlot);
			QM_Log.Info("Locker", "QM_Locker_RefusedRetry", string.Format("%1 into the weapon slot it was refused: %2", FilePath.StripPath(entry.m_sPrefab), moved));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return an item of the prefab in the inventory that is not inside a weapon
	protected static IEntity FindLooseItem(InventoryStorageManagerComponent manager, ResourceName prefab)
	{
		array<IEntity> items = {};
		manager.GetItems(items);
		foreach (IEntity item : items)
		{
			if (SCR_ResourceNameUtils.GetPrefabName(item) != prefab)
				continue;

			InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (!itemComponent || !itemComponent.GetParentSlot())
				continue;

			if (WeaponAttachmentsStorageComponent.Cast(itemComponent.GetParentSlot().GetStorage()))
				continue;

			return item;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ApplyEntity(IEntity owner, LoadContext context, InventoryStorageManagerComponent manager, BaseInventoryStorageComponent parentStorage, int slotId, string path, out string failure)
	{
		if (parentStorage && slotId != -1)
		{
			ResourceName prefab;
			if (!context.Read(prefab))
			{
				failure = path + ": prefab not readable";
				return false;
			}

			ResourceName currentPrefab = SCR_ResourceNameUtils.GetPrefabName(owner);
			// A partly used magazine in a pouch is replaced, so it comes back full. One inside a weapon is filled in place:
			// a weapon slot refuses a new item in the same frame its old one was deleted (the same "could not spawn,
			// slot after delete: NULL" an underbarrel grenade hit), and then the restore fails as well.
			bool inWeapon = WeaponAttachmentsStorageComponent.Cast(parentStorage) != null;
			bool partlyUsed = s_bRefillMagazines && owner && prefab == currentPrefab && IsPartlyUsedMagazine(owner);
			if (partlyUsed && inWeapon)
			{
				FillMagazine(owner);
				partlyUsed = false;
			}

			if (prefab != currentPrefab || partlyUsed)
			{
				if (owner && !manager.TryDeleteItem(owner))
				{
					failure = string.Format("%1: could not delete %2", path, FilePath.StripPath(currentPrefab));
					return false;
				}

				if (!manager.TrySpawnPrefabToStorage(prefab, parentStorage, slotId))
				{
					// A weapon slot can refuse an item while the weapon is busy (reload or muzzle switch after a shot).
					// The item goes into the inventory instead (any storage, InventoryStorageManagerComponent.c:41);
					// It is put into the weapon again after RETRY_REFUSED_MS (seen: the underbarrel launcher refuses its
					// grenade while it is still reloading after a shot). Items carried inside it are not handled here.
					if (inWeapon && manager.TrySpawnPrefabToStorage(prefab))
					{
						s_sNotes += string.Format(" %1 into the inventory instead of %2;", FilePath.StripPath(prefab), path);
						QM_RefusedSlot refused = new QM_RefusedSlot();
						refused.m_Manager = manager;
						refused.m_Storage = parentStorage;
						refused.m_iSlot = slotId;
						refused.m_sPrefab = prefab;
						s_aRefused.Insert(refused);
						return true;
					}

					IEntity stillThere = parentStorage.Get(slotId);
					failure = string.Format("%1: could not spawn %2 into slot %3 of %4 (slot after delete: %5)", path, prefab, slotId, parentStorage.ClassName(), stillThere);
					// A prefab the server does not know comes from a mod that is not loaded here
					Resource resource = Resource.Load(prefab);
					if (!resource || !resource.IsValid())
					{
						s_sReasonKey = "QM_Apply_ItemMissing";
						s_sReasonArg = prefab;
					}
					else
					{
						s_sReasonKey = "QM_Apply_ItemNoRoom";
						s_sReasonArg = FilePath.StripExtension(FilePath.StripPath(prefab.GetPath()));
					}
					return false;
				}

				owner = parentStorage.Get(slotId);
				if (!owner)
				{
					failure = string.Format("%1: slot %2 of %3 is empty after spawning %4", path, slotId, parentStorage.ClassName(), prefab);
					return false;
				}
			}
		}

		return ApplyStorages(owner, context, manager, path, failure);
	}

	//------------------------------------------------------------------------------------------------
	//! \return what the last Apply put elsewhere than the loadout says (empty: everything in place)
	static string GetNotes()
	{
		return s_sNotes;
	}

	//------------------------------------------------------------------------------------------------
	//! A magazine below its capacity (BaseMagazineComponent.c:23-25)
	protected static bool IsPartlyUsedMagazine(notnull IEntity item)
	{
		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
		return magazine && magazine.GetAmmoCount() < magazine.GetMaxAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	//! Fills a magazine in place, as the Game Master's refill does (SCR_RefillMagazineContextAction.c:100). The server
	//! count is right at once; the owner's weapon display catches up with the next shot or reload.
	protected static void FillMagazine(notnull IEntity item)
	{
		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
		if (magazine)
			magazine.SetAmmoCount(magazine.GetMaxAmmoCount());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ApplyStorages(IEntity owner, LoadContext context, InventoryStorageManagerComponent manager, string path, out string failure)
	{
		int storageCount;
		context.StartArray("storages", storageCount);
		if (storageCount == 0)
			return true;

		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		SCR_PlayerArsenalLoadout.FindStorageComponents(owner, candidates);

		for (int nStorage = 0; nStorage < storageCount; ++nStorage)
		{
			if (!context.StartObject())
			{
				failure = path + ": storage object not readable";
				return false;
			}

			string id;
			if (!context.Read(id))
			{
				failure = path + ": storage id not readable";
				return false;
			}

			BaseInventoryStorageComponent storage;
			foreach (BaseInventoryStorageComponent candidate : candidates)
			{
				if (QM_LoadoutApplier.GetStorageId(owner, candidate) == id)
				{
					storage = candidate;
					break;
				}
			}

			if (!storage)
			{
				failure = string.Format("%1: no storage %2", path, id);
				return false;
			}

			map<int, IEntity> slottedItems = new map<int, IEntity>();
			array<InventoryItemComponent> ownedItems = {};
			storage.GetOwnedItems(ownedItems, false);
			foreach (InventoryItemComponent item : ownedItems)
			{
				slottedItems.Insert(item.GetParentSlot().GetID(), item.GetOwner());
			}

			int slotCount;
			if (!context.StartMap("slots", slotCount))
			{
				failure = string.Format("%1/%2: slots not readable", path, id);
				return false;
			}

			// Read all slot keys first, so items the loadout does not list can be removed before anything is added.
			// Vanilla removes them at the end, which can exceed the character's weight or volume limit midway
			// (example: a heavy rocket backpack still on the character while a grenadier vest is added).
			array<string> slotKeys = {};
			for (int i = 0; i < slotCount; ++i)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey))
				{
					failure = string.Format("%1/%2: slot key %3 not readable", path, id, i);
					return false;
				}

				if (slotKey.ToInt(-1) == -1)
				{
					failure = string.Format("%1/%2: slot key '%3' is not a number", path, id, slotKey);
					return false;
				}

				slotKeys.Insert(slotKey);
			}

			set<int> listedSlots = new set<int>();
			foreach (string listedKey : slotKeys)
			{
				listedSlots.Insert(listedKey.ToInt());
			}

			array<int> leftoverSlots = {};
			foreach (int leftoverSlot, IEntity leftoverEntity : slottedItems)
			{
				if (!listedSlots.Contains(leftoverSlot))
					leftoverSlots.Insert(leftoverSlot);
			}

			foreach (int leftoverSlot : leftoverSlots)
			{
				IEntity leftover;
				slottedItems.Take(leftoverSlot, leftover);
				if (leftover && !manager.TryDeleteItem(leftover))
				{
					failure = string.Format("%1/%2[%3]: could not delete %4", path, ClassOf(id), leftoverSlot, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(leftover)));
					return false;
				}
			}

			foreach (string slotKey : slotKeys)
			{
				int childSlotId = slotKey.ToInt();
				IEntity existing;
				slottedItems.Take(childSlotId, existing);

				if (!context.StartObject(slotKey))
				{
					failure = string.Format("%1/%2[%3]: slot object not readable", path, id, slotKey);
					return false;
				}

				string childPath = string.Format("%1/%2[%3]", path, ClassOf(id), slotKey);
				if (!ApplyEntity(existing, context, manager, storage, childSlotId, childPath, failure))
					return false;

				if (!context.EndObject())
				{
					failure = childPath + ": slot object not closed";
					return false;
				}
			}

			if (!context.EndMap())
			{
				failure = string.Format("%1/%2: slots not closed", path, id);
				return false;
			}

			if (!context.EndObject())
			{
				failure = string.Format("%1/%2: storage object not closed", path, id);
				return false;
			}
		}

		return context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! Same as vanilla ApplyCharacterDataLoadoutString: labels, then the active weapon
	protected static bool ApplyCharacterData(IEntity owner, LoadContext context)
	{
		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(owner.FindComponent(SCR_EditableCharacterComponent));
		if (editable)
		{
			// The key in the string is the variable name vanilla wrote it with: "loadoutLabels"
			array<EEditableEntityLabel> loadoutLabels = {};
			if (!context.Read(loadoutLabels))
				return false;

			editable.SetCustomCharacterLabels_S(loadoutLabels);
		}

		int activeWeaponIdx;
		context.ReadDefault(activeWeaponIdx, -1);
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(owner.FindComponent(BaseWeaponManagerComponent));
		CharacterControllerComponent characterController = CharacterControllerComponent.Cast(owner.FindComponent(CharacterControllerComponent));
		if (!weaponManager || !characterController)
			return true;

		if (activeWeaponIdx == -1)
		{
			characterController.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedDeliberate, true);
			return true;
		}

		array<WeaponSlotComponent> slots = {};
		if (!weaponManager.GetWeaponsSlots(slots))
			return true;

		WeaponSlotComponent desiredSlot;
		WeaponSlotComponent fallbackSlot;
		foreach (WeaponSlotComponent slot : slots)
		{
			int slotIdx = slot.GetWeaponSlotIndex();
			if (slotIdx == activeWeaponIdx)
			{
				desiredSlot = slot;
				break;
			}

			if (!fallbackSlot && slotIdx < 3 && slot.GetWeaponEntity())
				fallbackSlot = slot;
		}

		IEntity weaponEntity;
		if (desiredSlot)
			weaponEntity = desiredSlot.GetWeaponEntity();
		else if (fallbackSlot)
			weaponEntity = fallbackSlot.GetWeaponEntity();

		characterController.TryEquipRightHandItem(weaponEntity, EEquipItemType.EEquipTypeWeapon, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static string ClassOf(string id)
	{
		int colon = id.IndexOf(":");
		if (colon < 0)
			return id;

		return id.Substring(0, colon);
	}
}
