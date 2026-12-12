//! Applies a QM loadout model (QM_LoadoutModel) to a character. Same steps as the vanilla
//! SCR_PlayerArsenalLoadout.ApplyLoadoutString (SCR_PlayerArsenalLoadout.c:383-591), rebuilt from public calls so QM
//! can name the step that fails, with three differences:
//! - storages are found by class and position (QM_LoadoutStorage), not by the GUID of the prefab that defines them;
//! - clothing goes to a free slot of its area type when its saved slot does not take it (mod slots shift);
//! - lenient (the default, locker.strictApply off, Ben 11 December 2026): an item that cannot be spawned (its mod is
//!   not loaded, no room) is skipped with what it holds, the rest is applied and the skipped items are named.
//!   Strict: the first failure stops, as vanilla does; QM_LoadoutApplier then puts the previous gear back.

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

	//! For the running Apply: skip what fails instead of stopping (lenient)
	protected static bool s_bLenient;

	//! For the running Apply: what went elsewhere than saved (moved clothing, refused weapon slots)
	protected static string s_sNotes;

	//! For the running Apply: names of the skipped items (lenient) and how many items they held in total
	protected static ref array<string> s_aSkipped;
	protected static ref array<ResourceName> s_aSkippedPrefabs;
	//! For the running Apply: the prefab of each skipped item itself (not what it held), in skip order
	protected static ref array<ResourceName> s_aSkippedItems;

	//! For the running Apply: readable reason of a failure for the Game Master (string key and argument)
	protected static string s_sReasonKey;
	protected static string s_sReasonArg;

	//------------------------------------------------------------------------------------------------
	//! \param[out] failure path and reason of the first failed step (strict), empty on success
	//! \param refillMagazines a magazine whose prefab already matches stays in place, as in vanilla; true replaces it
	//! with a full one if it is partly used (a new loadout). Off when the previous gear is put back, so a failed
	//! apply never refills anything.
	//! \param lenient skip what fails (GetSkipped) instead of stopping at it
	//! \return true if the loadout was applied (lenient: possibly with skipped items)
	static bool Apply(notnull IEntity owner, notnull QM_LoadoutModel model, out string failure, bool refillMagazines = false, bool lenient = false)
	{
		s_bRefillMagazines = refillMagazines;
		s_bLenient = lenient;
		s_sNotes = string.Empty;
		s_aSkipped = {};
		s_aSkippedPrefabs = {};
		s_aSkippedItems = {};
		s_sReasonKey = "QM_Apply_Technical";
		s_sReasonArg = string.Empty;
		s_aRefused = {};

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(owner.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
		{
			failure = "character has no InventoryStorageManagerComponent";
			return false;
		}

		if (!ApplyStorages(owner, model.m_Root, manager, "character", failure))
			return false;

		if (!ApplyCharacterData(owner, model))
		{
			failure = "character data (labels, active weapon) not applied";
			return false;
		}

		ScheduleRetry();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Readable reason of the last failed Apply: a QM string key and its argument
	static void GetReason(out string key, out string arg)
	{
		key = s_sReasonKey;
		arg = s_sReasonArg;
	}

	//------------------------------------------------------------------------------------------------
	//! \return what the last Apply put elsewhere than the loadout says (empty: everything in place)
	static string GetNotes()
	{
		return s_sNotes;
	}

	//------------------------------------------------------------------------------------------------
	//! Items the last lenient Apply skipped: "name (reason)" per skipped item, and every prefab left out with them
	//! (an item and what it holds)
	static void GetSkipped(notnull array<string> outNames, notnull array<ResourceName> outPrefabs)
	{
		if (s_aSkipped)
			outNames.Copy(s_aSkipped);

		if (s_aSkippedPrefabs)
			outPrefabs.Copy(s_aSkippedPrefabs);
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab of each item the last lenient Apply skipped, without what it held
	static void GetSkippedItems(notnull array<ResourceName> outPrefabs)
	{
		if (s_aSkippedItems)
			outPrefabs.Copy(s_aSkippedItems);
	}

	//------------------------------------------------------------------------------------------------
	//! A step failed. Lenient: the node and what it holds are skipped and the apply goes on (true). Strict: the reason is
	//! kept and the apply stops (false).
	protected static bool Fail(QM_LoadoutNode node, string message, string reasonKey, string reasonArg, out string failure)
	{
		if (s_bLenient && node)
		{
			s_aSkipped.Insert(string.Format("%1 (%2)", QM_LoadoutModel.NameOf(node.m_sPrefab), message));
			s_aSkippedItems.Insert(node.m_sPrefab);
			node.CollectPrefabs(s_aSkippedPrefabs);
			return true;
		}

		failure = message;
		s_sReasonKey = reasonKey;
		s_sReasonArg = reasonArg;
		return false;
	}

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

	//------------------------------------------------------------------------------------------------
	//! Puts the node's item into the slot (replacing what is there unless it is the same prefab), then its storages
	protected static bool ApplyNode(IEntity existing, notnull QM_LoadoutNode node, InventoryStorageManagerComponent manager, notnull BaseInventoryStorageComponent parentStorage, int slotId, string path, out string failure)
	{
		ResourceName prefab = node.m_sPrefab;
		IEntity owner = existing;
		ResourceName currentPrefab = SCR_ResourceNameUtils.GetPrefabName(owner);
		bool samePrefab = owner && QM_LoadoutApplier.ToGuid(prefab) == QM_LoadoutApplier.ToGuid(currentPrefab);

		// A partly used magazine in a pouch is replaced, so it comes back full. One inside a weapon is filled in place:
		// a weapon slot refuses a new item in the same frame its old one was deleted (the same "could not spawn,
		// slot after delete: NULL" an underbarrel grenade hit), and then the restore fails as well.
		bool inWeapon = WeaponAttachmentsStorageComponent.Cast(parentStorage) != null;
		bool partlyUsed = s_bRefillMagazines && samePrefab && IsPartlyUsedMagazine(owner);
		if (partlyUsed && inWeapon)
		{
			FillMagazine(owner);
			partlyUsed = false;
		}

		if (!samePrefab || partlyUsed)
		{
			// A prefab the server does not know comes from a mod that is not loaded here. Checked before the old item is
			// deleted, so a lenient apply leaves the player what was there.
			Resource resource = Resource.Load(prefab);
			if (!resource || !resource.IsValid())
				return Fail(node, string.Format("%1: %2 is not loaded on this server", path, prefab), "QM_Apply_ItemMissing", prefab, failure);

			if (owner && !manager.TryDeleteItem(owner))
				return Fail(node, string.Format("%1: could not delete %2", path, FilePath.StripPath(currentPrefab)), "QM_Apply_Technical", string.Empty, failure);

			bool spawned = manager.TrySpawnPrefabToStorage(prefab, parentStorage, slotId);
			if (!spawned && inWeapon)
			{
				// The saved slot may be another kind of slot on this modset: a free slot that takes the item
				int freeSlot = SpawnIntoFreeWeaponSlot(manager, parentStorage, prefab, slotId);
				if (freeSlot != -1)
				{
					s_sNotes += string.Format(" %1 into weapon slot %2 instead of %3;", QM_LoadoutModel.NameOf(prefab), freeSlot, slotId);
					slotId = freeSlot;
					spawned = true;
				}
			}

			if (!spawned)
			{
				// A weapon slot can refuse an item while the weapon is busy (reload or muzzle switch after a shot).
				// The item goes into the inventory instead (any storage, InventoryStorageManagerComponent.c:41);
				// It is put into the weapon again after RETRY_REFUSED_MS (seen: the underbarrel launcher refuses its
				// grenade while it is still reloading after a shot). Items carried inside it are not handled here.
				if (inWeapon && manager.TrySpawnPrefabToStorage(prefab))
				{
					s_sNotes += string.Format(" %1 into the inventory instead of %2;", QM_LoadoutModel.NameOf(prefab), path);
					QM_RefusedSlot refused = new QM_RefusedSlot();
					refused.m_Manager = manager;
					refused.m_Storage = parentStorage;
					refused.m_iSlot = slotId;
					refused.m_sPrefab = prefab;
					s_aRefused.Insert(refused);
					return true;
				}

				IEntity stillThere = parentStorage.Get(slotId);
				string message = string.Format("%1: could not spawn %2 into slot %3 of %4 (slot after delete: %5)", path, prefab, slotId, parentStorage.ClassName(), stillThere);
				return Fail(node, message, "QM_Apply_ItemNoRoom", QM_LoadoutModel.NameOf(prefab), failure);
			}

			owner = parentStorage.Get(slotId);
			if (!owner)
				return Fail(node, string.Format("%1: slot %2 of %3 is empty after spawning %4", path, slotId, parentStorage.ClassName(), prefab), "QM_Apply_Technical", string.Empty, failure);
		}

		return ApplyStorages(owner, node, manager, path, failure);
	}

	//------------------------------------------------------------------------------------------------
	//! The node's storages on its entity: items the model does not list are removed first, then each listed item is
	//! put in (ApplyNode). A storage is the m_iIndex-th of its class on the entity.
	protected static bool ApplyStorages(notnull IEntity owner, notnull QM_LoadoutNode node, InventoryStorageManagerComponent manager, string path, out string failure)
	{
		if (node.m_aStorages.IsEmpty())
			return true;

		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		SCR_PlayerArsenalLoadout.FindStorageComponents(owner, candidates);

		foreach (QM_LoadoutStorage saved : node.m_aStorages)
		{
			string storagePath = string.Format("%1/%2", path, saved.m_sClass);
			BaseInventoryStorageComponent storage = FindStorage(candidates, saved);
			if (!storage)
			{
				// The entity has no such storage (another soldier, an item a mod changed): what it would hold is skipped
				if (!SkipStorage(saved, string.Format("%1: no storage %2 #%3", path, saved.m_sClass, saved.m_iIndex), failure))
					return false;

				continue;
			}

			map<int, IEntity> slottedItems = new map<int, IEntity>();
			array<InventoryItemComponent> ownedItems = {};
			storage.GetOwnedItems(ownedItems, false);
			foreach (InventoryItemComponent item : ownedItems)
			{
				slottedItems.Insert(item.GetParentSlot().GetID(), item.GetOwner());
			}

			// Target slot per item. Slots added by mods (GRS, SHS, FORTEX ...) are numbered by character prefab and
			// mod load order, so on the character's own clothing slots the saved number can point at a slot of
			// another kind. Clothing then goes to a free slot of its area type.
			array<int> targetSlots = {};
			EquipedLoadoutStorageComponent equipped = EquipedLoadoutStorageComponent.Cast(storage);
			if (equipped)
			{
				MapClothSlots(equipped, saved, targetSlots);
			}
			else if (WeaponAttachmentsStorageComponent.Cast(storage))
			{
				MapWeaponSlots(storage, saved, slottedItems, targetSlots);
			}
			else
			{
				foreach (QM_LoadoutNode child : saved.m_aNodes)
					targetSlots.Insert(child.m_iSlot);
			}

			// Remove the items the model does not list before anything is added. Vanilla removes them at the end, which
			// can exceed the character's weight or volume limit midway (example: a heavy rocket backpack still on the
			// character while a grenadier vest is added).
			set<int> listedSlots = new set<int>();
			foreach (int listedSlot : targetSlots)
				listedSlots.Insert(listedSlot);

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
					string message = string.Format("%1[%2]: could not delete %3", storagePath, leftoverSlot, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(leftover)));
					// Lenient: the old item simply stays; strict: stop
					if (!s_bLenient)
						return Fail(null, message, "QM_Apply_Technical", string.Empty, failure);

					s_sNotes += " kept " + QM_LoadoutModel.NameOf(SCR_ResourceNameUtils.GetPrefabName(leftover)) + " (could not delete);";
				}
			}

			foreach (int nChild, QM_LoadoutNode child : saved.m_aNodes)
			{
				int childSlotId = targetSlots[nChild];
				IEntity existing;
				slottedItems.Take(childSlotId, existing);
				string childPath = string.Format("%1[%2]", storagePath, child.m_iSlot);
				if (!ApplyNode(existing, child, manager, storage, childSlotId, childPath, failure))
					return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The m_iIndex-th storage of the saved class among the entity's storages, in FindStorageComponents order
	protected static BaseInventoryStorageComponent FindStorage(notnull set<BaseInventoryStorageComponent> candidates, notnull QM_LoadoutStorage saved)
	{
		int seen;
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			if (candidate.ClassName() != saved.m_sClass)
				continue;

			if (seen == saved.m_iIndex)
				return candidate;

			seen++;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A whole storage cannot be used: lenient skips each item it holds, strict stops
	protected static bool SkipStorage(notnull QM_LoadoutStorage saved, string message, out string failure)
	{
		if (!s_bLenient)
			return Fail(null, message, "QM_Apply_NotCompatible", string.Empty, failure);

		foreach (QM_LoadoutNode child : saved.m_aNodes)
			Fail(child, message, "QM_Apply_NotCompatible", string.Empty, failure);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Target slot for each attachment of a weapon. Mods that add attachment slots (AttachmentFramework, RIS Laser
	//! Attachments, Tactical Animation Overhaul ...) renumber them: on the Fsch modset the M16's flash hider sits in
	//! slot 10, in a loadout saved on vanilla in slot 4 (12 December 2026). So, like clothing by its area type, an
	//! attachment goes by its attachment type (QM_LoadoutNode.m_sAttach). In this order, each step only on slots no
	//! earlier step took:
	//! 1. the saved slot holds the same prefab: kept;
	//! 2. another slot holds the same prefab (a default the weapon brings): that slot, so the default stays;
	//! 3. the saved slot takes the attachment type: kept;
	//! 4. the first slot that takes the type.
	//! Steps 1 and 2 come first for every item, because rail slots share types: a light must not take the slot whose
	//! default grip or laser the loadout lists (RHS AK-74M with Zenitco rails, weapon sweep 12 December 2026).
	//! Without a match (magazines, items without a type such as the M21's camouflage wrap) an item keeps its number;
	//! ApplyNode tries the free slots if a slot refuses it.
	protected static void MapWeaponSlots(notnull BaseInventoryStorageComponent storage, notnull QM_LoadoutStorage saved, notnull map<int, IEntity> slottedItems, notnull array<int> outTargets)
	{
		set<int> taken = new set<int>();
		array<bool> placed = {};
		foreach (QM_LoadoutNode child : saved.m_aNodes)
		{
			outTargets.Insert(child.m_iSlot);
			bool same = HoldsPrefab(slottedItems, child.m_iSlot, child.m_sPrefab);
			placed.Insert(same);
			if (same)
				taken.Insert(child.m_iSlot);
		}

		int slotCount = storage.GetSlotsCount();
		for (int step = 2; step <= 4; step++)
		{
			foreach (int i, QM_LoadoutNode child : saved.m_aNodes)
			{
				if (placed[i])
					continue;

				typename attachType = child.m_sAttach.ToType();
				int target = -1;
				if (step == 3)
				{
					if (!taken.Contains(child.m_iSlot) && AttachSlotTakes(storage, child.m_iSlot, attachType))
						target = child.m_iSlot;
				}
				else
				{
					for (int id = 0; id < slotCount && target == -1; id++)
					{
						if (taken.Contains(id))
							continue;

						if ((step == 2 && HoldsPrefab(slottedItems, id, child.m_sPrefab)) || (step == 4 && AttachSlotTakes(storage, id, attachType)))
							target = id;
					}
				}

				if (target == -1)
					continue;

				placed[i] = true;
				taken.Insert(target);
				outTargets[i] = target;
				if (target != child.m_iSlot)
					s_sNotes += string.Format(" %1 from weapon slot %2 to %3;", QM_LoadoutModel.NameOf(child.m_sPrefab), child.m_iSlot, target);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsPrefab(notnull map<int, IEntity> slottedItems, int slotId, ResourceName prefab)
	{
		IEntity there = slottedItems.Get(slotId);
		return there && QM_LoadoutApplier.ToGuid(SCR_ResourceNameUtils.GetPrefabName(there)) == QM_LoadoutApplier.ToGuid(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Does the weapon slot take attachments of this type? The slot's owner is an AttachmentSlotComponent
	//! (InventoryStorageSlot.GetParentContainer, generated/InventorySystem/InventoryStorageSlot.c:22; as in
	//! SCR_InventoryGearInspectionSlotUI.c:70-79) and the item's type must inherit the slot's
	//! (SCR_CompatibleAttachmentPredicate, SCR_InventoryStorageManagerComponent.c:183-197)
	protected static bool AttachSlotTakes(notnull BaseInventoryStorageComponent storage, int slotId, typename attachType)
	{
		// Slot IDs run from 0 to GetSlotsCount() - 1 (BaseInventoryStorageComponent.c:43,49)
		if (!attachType || slotId < 0 || slotId >= storage.GetSlotsCount())
			return false;

		InventoryStorageSlot slot = storage.GetSlot(slotId);
		AttachmentSlotComponent attachmentSlot;
		if (slot)
			attachmentSlot = AttachmentSlotComponent.Cast(slot.GetParentContainer());

		if (!attachmentSlot || !attachmentSlot.GetAttachmentSlotType())
			return false;

		return attachType.IsInherited(attachmentSlot.GetAttachmentSlotType().Type());
	}

	//------------------------------------------------------------------------------------------------
	//! A weapon slot refused the prefab: the first free slot of the weapon that takes it (the engine's own check
	//! in TrySpawnPrefabToStorage). \return the slot, -1 if none takes it
	protected static int SpawnIntoFreeWeaponSlot(notnull InventoryStorageManagerComponent manager, notnull BaseInventoryStorageComponent storage, ResourceName prefab, int refusedSlot)
	{
		// Slot IDs run from 0 to GetSlotsCount() - 1 (BaseInventoryStorageComponent.c:43,49)
		for (int id = 0, count = storage.GetSlotsCount(); id < count; id++)
		{
			if (id == refusedSlot || storage.Get(id))
				continue;

			if (manager.TrySpawnPrefabToStorage(prefab, storage, id))
				return id;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Target slot for each item of the character's clothing storage. An item keeps its saved slot when the slot there
	//! takes its area type, or when it is no clothing. Otherwise it goes to the first slot of its area type that no
	//! other item uses (EquipedLoadoutStorageComponent.GetSlotsFromArea,
	//! generated/InventorySystem/EquipedLoadoutStorageComponent.c:27). Without one it keeps its number and fails there
	//! (strict) or is skipped (lenient), with the usual reason.
	protected static void MapClothSlots(notnull EquipedLoadoutStorageComponent storage, notnull QM_LoadoutStorage saved, notnull array<int> outTargets)
	{
		array<string> areas = {};
		array<bool> fits = {};
		set<int> taken = new set<int>();
		foreach (QM_LoadoutNode child : saved.m_aNodes)
		{
			outTargets.Insert(child.m_iSlot);
			string area = child.m_sArea;
			if (area.IsEmpty())
				area = QM_LoadoutModel.AreaOf(child.m_sPrefab);

			bool fit = area.IsEmpty() || SlotTakes(storage, child.m_iSlot, area.ToType());
			areas.Insert(area);
			fits.Insert(fit);
			if (fit)
				taken.Insert(child.m_iSlot);
		}

		foreach (int i, QM_LoadoutNode moved : saved.m_aNodes)
		{
			if (fits[i])
				continue;

			array<ref LoadoutSlotInfo> candidates = {};
			storage.GetSlotsFromArea(areas[i].ToType(), candidates);
			foreach (LoadoutSlotInfo candidate : candidates)
			{
				int id = candidate.GetID();
				if (taken.Contains(id))
					continue;

				taken.Insert(id);
				outTargets[i] = id;
				s_sNotes += string.Format(" %1 from slot %2 to %3;", QM_LoadoutModel.NameOf(moved.m_sPrefab), moved.m_iSlot, id);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Does the character slot take items of this area type? GetSlotFromArea's rule: the item's area type inherits the
	//! slot's (EquipedLoadoutStorageComponent.c:18-19; LoadoutSlotInfo.GetAreaType, LoadoutSlotInfo.c:14)
	protected static bool SlotTakes(notnull EquipedLoadoutStorageComponent storage, int slotId, typename area)
	{
		// Slot IDs of the character storage run from 0 to GetSlotsCount() - 1 (BaseInventoryStorageComponent.c:43,49)
		if (!area || slotId < 0 || slotId >= storage.GetSlotsCount())
			return false;

		LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(slotId));
		if (!slot)
			return false;

		LoadoutAreaType slotArea = slot.GetAreaType();
		return slotArea && area.IsInherited(slotArea.Type());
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
	//! Same as vanilla ApplyCharacterDataLoadoutString (SCR_PlayerArsenalLoadout.c:534): labels, then the active weapon
	protected static bool ApplyCharacterData(IEntity owner, notnull QM_LoadoutModel model)
	{
		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(owner.FindComponent(SCR_EditableCharacterComponent));
		if (editable)
		{
			array<EEditableEntityLabel> loadoutLabels = {};
			foreach (int label : model.m_aLabels)
				loadoutLabels.Insert(label);

			editable.SetCustomCharacterLabels_S(loadoutLabels);
		}

		int activeWeaponIdx = model.m_iActiveWeapon;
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
}
