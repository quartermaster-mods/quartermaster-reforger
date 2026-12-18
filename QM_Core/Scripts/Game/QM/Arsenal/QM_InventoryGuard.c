//! Inventory guard (design: Arsenal whitelist, Enforcement; M4). Loadout editor mods such as Bacon Loadout Editor
//! spawn items through their own RPCs and skip the take check (RpcAsk_ArsenalRequestItem_), so the server checks
//! every item that lands in a player's inventory, whatever put it there, and removes what the player's role may not
//! carry (QM_RuleEngine). OnItemAdded runs after the server completed an insert or move
//! (InventoryStorageManagerComponent.c:115-116, SCR_InventoryStorageManagerComponent.c:531); the M4 diagnosis showed
//! it on the dedicated server for crate takes and for Bacon.
//!
//! Which items are checked:
//! - Newly spawned items only, unless arsenal.guardPickups is on: picking up from the ground, the dead and vehicles
//!   stays free. An item counts as known once it left any scripted inventory (characters alive or dead, vehicles):
//!   ScriptedInventoryStorageManagerComponent.OnItemRemoved (:19; SCR_InventoryStorageManagerComponent.c:547 and
//!   SCR_ArsenalInventoryStorageManagerComponent.c:97 call super). Everything else is new: spawned by an arsenal,
//!   a loadout editor mod or a script. InventoryItemComponent is an engine class and cannot be modded, so there is
//!   no spawn time per item. Items a mission or a GM placed on the ground count as new as well.
//! - Parts of a weapon that arrive with it (fixed magazines such as a shotgun tube, built-in handguards, the
//!   attachments of a weapon spawned as a whole) belong to the weapon and are not checked on their own: the weapon
//!   entered the same player's inventory within SAME_SPAWN_MS. Something attached later to a weapon is checked.
//! - QM's own loadouts (locker, base kits) are exempt while they are applied (Suspend), the Game Master always
//!   (QM_RuleEngine), identity items always.
class QM_InventoryGuard
{
	//! A crate take this recent names the source in the log
	static const float RECENT_TAKE_MS = 2000;

	//! A part that arrives within this time after its weapon belongs to it
	static const float SAME_SPAWN_MS = 100;

	//! QM's own loadouts are exempt for this long after they were applied
	static const float SUSPEND_MS = 3000;

	protected static ref map<int, float> s_mSuspendedUntil;
	protected static ref map<int, ResourceName> s_mLastTake;
	protected static ref map<int, float> s_mLastTakeAt;
	//! Items that left a scripted inventory once; picking them up again is free with guardPickups off. The entity is
	//! kept next to its RplId because the engine may hand a deleted item's RplId to a new item: a weak entity
	//! reference becomes null when the item is deleted, so a reused RplId never counts as known.
	protected static ref map<RplId, IEntity> s_mKnown;
	//! When an item last entered a player's inventory (RplId), for the weapon part rule
	protected static ref map<RplId, float> s_mAddedAt;

	//------------------------------------------------------------------------------------------------
	//! Exempts the player's inventory for SUSPEND_MS, while QM applies a loadout (QM_LoadoutApplier.Apply)
	static void Suspend(int playerId)
	{
		if (playerId <= 0)
			return;

		if (!s_mSuspendedUntil)
			s_mSuspendedUntil = new map<int, float>();

		s_mSuspendedUntil.Set(playerId, Now() + SUSPEND_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! The take check passed a crate take; the guard log names the source of the item
	static void NoteArsenalTake(int playerId, ResourceName prefab)
	{
		if (!s_mLastTake)
		{
			s_mLastTake = new map<int, ResourceName>();
			s_mLastTakeAt = new map<int, float>();
		}

		s_mLastTake.Set(playerId, prefab);
		s_mLastTakeAt.Set(playerId, Now());
	}

	//------------------------------------------------------------------------------------------------
	//! Server: called for every item added to a player character's inventory
	static void OnItemAdded(int playerId, notnull SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storageOwner, notnull IEntity item, bool deferred = false)
	{
		QM_Config config = QM_Config.Get();
		if (config.m_sArsenalGuard == QM_Config.GUARD_OFF || IsSuspended(playerId))
			return;

		if (item.FindComponent(SCR_IdentityInventoryItemComponent))
			return;

		IEntity character = manager.GetOwner();
		ResourceName prefab = PrefabOf(item);
		RplId id = IdOf(item);
		float now = Now();
		if (!s_mAddedAt)
			s_mAddedAt = new map<RplId, float>();

		// A deferred call keeps the time the item really arrived
		float addedAt;
		if (deferred && id.IsValid() && s_mAddedAt.Find(id, addedAt))
			now = addedAt;
		else if (id.IsValid())
			s_mAddedAt.Set(id, now);

		IEntity known;
		bool fresh = !id.IsValid() || !s_mKnown || !s_mKnown.Find(id, known) || known != item;
		// arsenal.enemyWeapons "pickup": enemy weapons and their ammo from the ground, the dead and vehicles pass,
		// also with guardPickups on, whatever the role (Ben, 18 December 2026)
		if (!fresh && QM_RuleStore.Get().GetContext().m_bEnemyWeaponsPickup && QM_RuleEngine.IsEnemyWeaponOrAmmo(character, prefab))
			return;

		// Without arsenal.guardPickups, picked up items are only checked against arsenal.enemyWeapons/enemyClothing
		bool enemyOnly = !fresh && !config.m_bArsenalGuardPickups;
		if (enemyOnly && !QM_RuleStore.Get().GetContext().m_bBlockEnemyWeapons && !QM_RuleStore.Get().GetContext().m_bBlockEnemyClothing)
			return;

		if (IsPartOfItsWeapon(storageOwner, character, now))
			return;

		if (IsBuiltInPart(item, character))
		{
			if (ArrivedWithParent(item, now))
				return;

			// The parts of a vest may be reported before the vest itself: look again one frame later
			if (!deferred)
			{
				GetGame().GetCallqueue().CallLater(OnItemAddedLater, 0, false, playerId, manager, storageOwner, item);
				return;
			}
		}

		string reason;
		int max = -1;
		if (enemyOnly)
		{
			if (!QM_RuleEngine.IsEnemyBlocked(playerId, character, prefab, reason))
				return;
		}
		else
		{
			bool allowed = QM_RuleEngine.IsAllowed(playerId, character, prefab, reason);
			if (allowed && !QM_RuleEngine.ExceedsMax(playerId, character, prefab, 0, reason, max))
				return;
		}

		string name = NameOf(item, prefab);
		string source = "spawned by another mod or system";
		if (!fresh)
			source = "picked up";
		else if (IsRecentArsenalTake(playerId, prefab))
			source = "taken from an arsenal crate";
		else
		{
			// A part that came inside a crate item, such as the plates of a vest (Ben's test, 18 December 2026: the
			// log said "spawned by another mod or system")
			IEntity holder = item.GetParent();
			while (holder && holder != character)
			{
				if (IsRecentArsenalTake(playerId, PrefabOf(holder)))
				{
					source = "came with " + FilePath.StripPath(PrefabOf(holder)) + " from an arsenal crate";
					break;
				}

				holder = holder.GetParent();
			}
		}

		bool remove = config.m_sArsenalGuard == QM_Config.GUARD_REMOVE;
		string verb = "would remove (arsenal.guard=log)";
		if (remove)
			verb = "removes";

		QM_Log.Info("Arsenal", "QM_Guard_Removed", string.Format("player %1: %2 %3 [%4], %5: %6", playerId, verb, FilePath.StripPath(prefab), CategoryOf(prefab), source, reason));

		if (remove)
			GetGame().GetCallqueue().CallLater(Remove, 0, false, manager, item, playerId, name, max);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player spawned (QM_BaseGameMode.OnPlayerSpawnFinalize_S). Checks once what the character carries:
	//! gear from a vanilla or saved arsenal loadout or another mod may have arrived before the player controlled the
	//! character, past OnItemAdded. Skipped while QM's own base kit or locker loadout is being applied (Suspend).
	static void SweepAfterSpawn(int playerId, IEntity character)
	{
		QM_Config config = QM_Config.Get();
		if (!character || playerId <= 0 || config.m_sArsenalGuard == QM_Config.GUARD_OFF)
			return;

		if (IsSuspended(playerId))
		{
			QM_Log.Info("Arsenal", "QM_Guard_SpawnSweep", string.Format("player %1: skipped, QM applied the role's base kit or a locker loadout", playerId));
			return;
		}

		if (QM_RuleEngine.IsArsenalExempt(playerId))
			return;

		string factionKey;
		SCR_Faction faction = QM_RuleEngine.FactionOf(character);
		if (faction)
			factionKey = faction.GetFactionKey();

		array<IEntity> items = {};
		array<string> reasons = {};
		array<int> maxima = {};
		int checkedItems = SelectForRemoval(character, QM_RuleEngine.ProfileOf(playerId, factionKey), QM_RuleStore.Get().GetContext(), factionKey, items, reasons, maxima);

		bool remove = config.m_sArsenalGuard == QM_Config.GUARD_REMOVE;
		string verb = "would remove (arsenal.guard=log)";
		if (remove)
			verb = "removes";

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		foreach (int i, IEntity item : items)
		{
			// Gone already: it was inside a vest or backpack removed earlier in this loop (11 December 2026, Fsch)
			if (!item)
				continue;

			ResourceName prefab = PrefabOf(item);
			QM_Log.Info("Arsenal", "QM_Guard_Removed", string.Format("player %1: %2 %3 [%4], carried at spawn: %5", playerId, verb, FilePath.StripPath(prefab), CategoryOf(prefab), reasons[i]));
			if (remove)
				Remove(manager, item, playerId, NameOf(item, prefab), maxima[i]);
		}

		QM_Log.Info("Arsenal", "QM_Guard_SpawnSweep", string.Format("player %1: %2 items checked, %3 not allowed", playerId, checkedItems, items.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! The rule model applied to everything a character carries, without player lookups (self-test too).
	//! Items inside a weapon (magazine, attachment) go with their weapon and are not selected, but a loaded magazine
	//! counts towards "max". Of a prefab over its "max", only the surplus is selected.
	//! \param[out] outMax per selected item the "max" it exceeds, -1 if it is not allowed at all
	//! \return how many items were checked
	static int SelectForRemoval(notnull IEntity character, QM_RuleProfile profile, notnull QM_RuleContext context, string factionKey, notnull array<IEntity> outItems, notnull array<string> outReasons, notnull array<int> outMax)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		foreach (IEntity listedItem : listed)
		{
			if (listedItem)
				items.Insert(listedItem);
		}

		// Kept so far per prefab GUID, for "max"; items inside weapons first, they always stay
		map<string, int> kept = new map<string, int>();
		array<IEntity> loose = {};
		foreach (IEntity item : items)
		{
			if (IsInsideWeapon(item, character) || IsBuiltInPart(item, character))
				Keep(kept, item);
			else
				loose.Insert(item);
		}

		int checkedItems;
		foreach (IEntity item : loose)
		{
			if (item.FindComponent(SCR_IdentityInventoryItemComponent))
				continue;

			checkedItems++;
			ResourceName prefab = PrefabOf(item);
			string reason;
			if (!QM_RuleEngine.Evaluate(profile, context, prefab, reason, factionKey))
			{
				outItems.Insert(item);
				outReasons.Insert(reason);
				outMax.Insert(-1);
				continue;
			}

			string guid = QM_LoadoutApplier.ToGuid(prefab);
			int max = -1;
			if (profile)
				max = profile.MaxOf(guid);

			if (max >= 0 && kept.Get(guid) >= max)
			{
				outItems.Insert(item);
				outReasons.Insert(string.Format("max %1 of profile '%2' reached", max, profile.m_sId));
				outMax.Insert(max);
				continue;
			}

			Keep(kept, item);
		}

		return checkedItems;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Keep(notnull map<string, int> kept, IEntity item)
	{
		string guid = QM_LoadoutApplier.ToGuid(PrefabOf(item));
		kept.Set(guid, kept.Get(guid) + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! A part that comes with the item it sits in, for example the pouches, holster and canteen holder of an ALICE
	//! vest: it hangs in another item, not on the character, and no arsenal catalog lists it, so nobody can take it
	//! on its own. A catalogued part counts too when its attributes hide it and forbid dragging (QM_ItemDatabase.IsHiddenPart);
	//! visible parts such as armour plates are checked as before. Without this, "unclassified: deny" removed them from a vest the role may wear. Catalogued items
	//! inside clothing (a rifle in a backpack) are still checked. During play OnItemAdded also asks ArrivedWithParent,
	//! so an uncatalogued item put into a backpack later is checked as before; the spawn sweep sees parts and
	//! container together anyway.
	protected static bool IsBuiltInPart(notnull IEntity item, IEntity character)
	{
		// The storage's owner, not GetParent(): the parts in a vest's loadout slots (BaseLoadoutClothComponent) sit in
		// its ClothNodeStorageComponent, but are attached to the character's bones, so GetParent() is the character
		// (self-test QM_SelfTest_BuiltInParts, Vest_ALICE_rifleman.et)
		IEntity parent = ContainerOf(item);
		if (!parent || parent == character)
			return false;

		QM_ItemInfo info = QM_ItemDatabase.Get().Find(PrefabOf(item));
		if (!info || !info.m_bCatalogued)
			return true;

		// Catalogued, but hidden from the inventory and not draggable: a built-in part such as the storage of a GRS
		// backpack, also when an admin switched it off for everyone (Baku's log, 13 December 2026: 45 removed)
		return QM_ItemDatabase.IsHiddenPart(info);
	}

	//------------------------------------------------------------------------------------------------
	//! The item the given item is stored in (the owner of its parent slot's storage), else its entity parent
	protected static IEntity ContainerOf(notnull IEntity item)
	{
		InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (itemComponent && itemComponent.GetParentSlot())
		{
			BaseInventoryStorageComponent storage = itemComponent.GetParentSlot().GetStorage();
			if (storage)
				return storage.GetOwner();
		}

		return item.GetParent();
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnItemAddedLater(int playerId, SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		if (manager && item)
			OnItemAdded(playerId, manager, storageOwner, item, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Did the item's parent enter the inventory at the same time (SAME_SPAWN_MS), before or after the item?
	protected static bool ArrivedWithParent(notnull IEntity item, float itemAddedAt)
	{
		IEntity parent = ContainerOf(item);
		float parentAddedAt;
		return parent && s_mAddedAt && s_mAddedAt.Find(IdOf(parent), parentAddedAt) && Math.AbsFloat(itemAddedAt - parentAddedAt) <= SAME_SPAWN_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! A magazine or attachment in a weapon the character carries
	protected static bool IsInsideWeapon(notnull IEntity item, IEntity character)
	{
		IEntity parent = item.GetParent();
		return parent && parent != character && parent.FindComponent(BaseWeaponComponent);
	}

	//------------------------------------------------------------------------------------------------
	//! Deletes the item like the vanilla refund does (SCR_ResourcePlayerControllerInventoryComponent.c:684) and names it
	//! to the player. Called one frame after OnItemAdded, outside the inventory operation.
	//! \param max the "max" that was exceeded, -1 if the item is not allowed at all
	protected static void Remove(SCR_InventoryStorageManagerComponent manager, IEntity item, int playerId, string name, int max)
	{
		if (!item)
			return;

		if (!manager || !manager.TryDeleteItem(item))
			RplComponent.DeleteRplEntity(item, false);

		if (max >= 0)
			QM_LockerService.Notify(playerId, "QM_Arsenal_Max", name, max.ToString());
		else
			QM_LockerService.Notify(playerId, "QM_Arsenal_Removed", name);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: an item left a scripted inventory; picking it up again is not a new item
	static void NoteKnown(IEntity item)
	{
		RplId id = IdOf(item);
		if (!id.IsValid())
			return;

		if (!s_mKnown)
			s_mKnown = new map<RplId, IEntity>();

		s_mKnown.Set(id, item);
	}

	//------------------------------------------------------------------------------------------------
	//! A magazine or attachment that arrives in a weapon which entered the inventory just before is part of it
	protected static bool IsPartOfItsWeapon(BaseInventoryStorageComponent storageOwner, IEntity character, float now)
	{
		if (!storageOwner)
			return false;

		IEntity parent = storageOwner.GetOwner();
		if (!parent || parent == character || !parent.FindComponent(BaseWeaponComponent))
			return false;

		float parentAddedAt;
		return s_mAddedAt.Find(IdOf(parent), parentAddedAt) && now - parentAddedAt <= SAME_SPAWN_MS;
	}

	//------------------------------------------------------------------------------------------------
	static RplId IdOf(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsSuspended(int playerId)
	{
		if (!s_mSuspendedUntil)
			return false;

		float until;
		return s_mSuspendedUntil.Find(playerId, until) && Now() <= until;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsRecentArsenalTake(int playerId, ResourceName prefab)
	{
		if (!s_mLastTake || s_mLastTake.Get(playerId) != prefab)
			return false;

		return Now() - s_mLastTakeAt.Get(playerId) <= RECENT_TAKE_MS;
	}

	//------------------------------------------------------------------------------------------------
	static float Now()
	{
		// World time in ms, as SCR_AmbientVehicleSpawnPointComponent.c:260 uses it
		return GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName PrefabOf(IEntity entity)
	{
		if (!entity || !entity.GetPrefabData())
			return ResourceName.Empty;

		return entity.GetPrefabData().GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	//! Display name (often a string table key, QM_Text translates it on the client); file name as fallback
	protected static string NameOf(IEntity item, ResourceName prefab)
	{
		InventoryItemComponent component = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (component)
		{
			UIInfo info = component.GetUIInfo();
			if (info && !info.GetName().IsEmpty())
				return info.GetName();
		}

		return FilePath.StripExtension(FilePath.StripPath(prefab));
	}

	//------------------------------------------------------------------------------------------------
	protected static string CategoryOf(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().Find(prefab);
		if (info)
			return info.m_sCategory;

		return "-";
	}
}

//------------------------------------------------------------------------------------------------
//! Items leaving a character's (alive or dead) or a vehicle's inventory become known (see QM_InventoryGuard)
modded class ScriptedInventoryStorageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void OnItemRemoved(BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		super.OnItemRemoved(storageOwner, item);

		// An arsenal hands out new items; they must stay new for the guard
		if (item && Replication.IsServer() && !SCR_ArsenalInventoryStorageManagerComponent.Cast(this))
			QM_InventoryGuard.NoteKnown(item);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_InventoryStorageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void OnItemAdded(BaseInventoryStorageComponent storageOwner, IEntity item)
	{
		super.OnItemAdded(storageOwner, item);

		if (!item || !Replication.IsServer())
			return;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(GetOwner());
		if (playerId > 0)
			QM_InventoryGuard.OnItemAdded(playerId, this, storageOwner, item);
	}
}
