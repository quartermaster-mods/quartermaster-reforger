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
	static void OnItemAdded(int playerId, notnull SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storageOwner, notnull IEntity item)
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

		if (id.IsValid())
			s_mAddedAt.Set(id, now);

		IEntity known;
		bool fresh = !id.IsValid() || !s_mKnown || !s_mKnown.Find(id, known) || known != item;
		// Without arsenal.guardPickups, picked up items are only checked against arsenal.enemyWeapons/enemyClothing
		bool enemyOnly = !fresh && !config.m_bArsenalGuardPickups;
		if (enemyOnly && !QM_RuleStore.Get().GetContext().m_bBlockEnemyWeapons && !QM_RuleStore.Get().GetContext().m_bBlockEnemyClothing)
			return;

		if (IsPartOfItsWeapon(storageOwner, character, now))
			return;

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

		bool remove = config.m_sArsenalGuard == QM_Config.GUARD_REMOVE;
		string verb = "would remove (arsenal.guard=log)";
		if (remove)
			verb = "removes";

		QM_Log.Info("Arsenal", "QM_Guard_Removed", string.Format("player %1: %2 %3 [%4], %5: %6", playerId, verb, FilePath.StripPath(prefab), CategoryOf(prefab), source, reason));

		if (remove)
			GetGame().GetCallqueue().CallLater(Remove, 0, false, manager, item, playerId, name, max);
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
