//! Base kit on spawn (design: Roles, spawn and restart, "Base kit, three tiers"). Server only.
//! 1. The kit source in charge (sources.kits; QM's own: baseKits in roles.json): the loadout string for the
//!    character's faction (captured at the locker or written by hand), applied with QM_LoadoutApplier like a locker loadout.
//! 2. Otherwise, or if that kit does not fit the character, automatic: the spawned character keeps top, trousers, shoes and identity item, plus the
//!    first radio, map and compass it spawned with; everything else is removed.
class QM_BaseKit
{
	//------------------------------------------------------------------------------------------------
	//! \param[out] report short description of the result for the log
	static bool Apply(notnull IEntity character, QM_Role role, int playerId, out string report)
	{
		array<ref QM_BaseKitItem> listed = {};
		QM_RoleStore.Get().GetBaseKitItems(role, QM_LockerService.GetFactionKey(character), listed);

		// Map, compass and radio follow kits.map, kits.compass and kits.radio alone (Ben, 11 December 2026): off gives
		// none, on gives exactly one. One of them in baseKitItems is the admin's choice and replaces the soldier's own
		// (the setup page keeps its radio there); further ones and those switched off are left out.
		int onKinds = QM_Config.Get().GetKitItemFlags();
		int chosen;
		array<ref QM_BaseKitItem> items = {};
		string leftOut;
		foreach (QM_BaseKitItem item : listed)
		{
			int kind = KindOfPrefab(item.m_sPrefab);
			if (kind != 0 && ((onKinds & kind) == 0 || (chosen & kind) != 0))
			{
				leftOut += " " + FilePath.StripExtension(FilePath.StripPath(item.m_sPrefab));
				continue;
			}

			chosen |= kind;
			items.Insert(item);
		}

		bool applied = ApplyKit(character, role, playerId, onKinds & ~chosen, report);
		// A saved kit may bring kinds that are switched off
		report += RemoveKinds(character, KIT_ALL & ~onKinds);
		report += AddItems(character, items);
		if (!leftOut.IsEmpty())
			report += "; left out by kits.map/compass/radio:" + leftOut;

		// Switched on but neither chosen nor carried: the first of the faction's arsenal catalog
		int missing = onKinds & ~KindsCarried(character);
		if (missing != 0)
			report += AddFromCatalog(character, missing);

		if (((chosen | missing) & QM_Config.KIT_RADIO) != 0)
			QM_Radio.RetuneAfterLoadout(character, playerId);

		return applied;
	}

	//! QM_Config.KIT_MAP | KIT_COMPASS | KIT_RADIO
	static const int KIT_ALL = 7;

	//! Catalog choice per "faction:kind" (QM_Config.KIT_*), filled on first use (not a static table, rule 3)
	protected static ref map<string, ResourceName> s_mCatalogGadgets;

	//------------------------------------------------------------------------------------------------
	//! \return QM_Config.KIT_MAP, KIT_COMPASS or KIT_RADIO for a map, compass or hand radio prefab, else 0
	static int KindOfPrefab(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return 0;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source)
			return 0;

		if (SCR_BaseContainerTools.FindComponentSource(source, SCR_MapGadgetComponent))
			return QM_Config.KIT_MAP;
		if (SCR_BaseContainerTools.FindComponentSource(source, SCR_CompassComponent))
			return QM_Config.KIT_COMPASS;
		// Hand radio only: a radio backpack is clothing
		if (SCR_BaseContainerTools.FindComponentSource(source, SCR_RadioComponent) && !SCR_BaseContainerTools.FindComponentSource(source, BaseLoadoutClothComponent))
			return QM_Config.KIT_RADIO;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	protected static int KindOfEntity(IEntity item)
	{
		if (!item || item.FindComponent(BaseLoadoutClothComponent))
			return 0;
		if (item.FindComponent(SCR_MapGadgetComponent))
			return QM_Config.KIT_MAP;
		if (item.FindComponent(SCR_CompassComponent))
			return QM_Config.KIT_COMPASS;
		if (item.FindComponent(SCR_RadioComponent))
			return QM_Config.KIT_RADIO;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the kinds (QM_Config.KIT_*) the character carries
	protected static int KindsCarried(notnull IEntity character)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> items = {};
		manager.GetItems(items);
		int kinds;
		foreach (IEntity item : items)
		{
			kinds |= KindOfEntity(item);
		}

		return kinds;
	}

	//------------------------------------------------------------------------------------------------
	//! Deletes every carried item of the given kinds. \return the part of the log report
	protected static string RemoveKinds(notnull IEntity character, int kinds)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (kinds == 0 || !manager)
			return string.Empty;

		array<IEntity> items = {};
		manager.GetItems(items);
		string removed;
		foreach (IEntity item : items)
		{
			if (item && (KindOfEntity(item) & kinds) != 0 && manager.TryDeleteItem(item))
				removed += " " + FilePath.StripExtension(FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(item)));
		}

		if (removed.IsEmpty())
			return string.Empty;

		return "; switched off:" + removed;
	}

	//------------------------------------------------------------------------------------------------
	//! Adds the first map, compass or hand radio of the faction's item catalog for each kind given
	protected static string AddFromCatalog(notnull IEntity character, int kinds)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return string.Empty;

		string factionKey = QM_LockerService.GetFactionKey(character);
		string result;
		foreach (int kind : {QM_Config.KIT_MAP, QM_Config.KIT_COMPASS, QM_Config.KIT_RADIO})
		{
			if ((kinds & kind) == 0)
				continue;

			ResourceName prefab = CatalogGadget(factionKey, kind);
			string name = FilePath.StripExtension(FilePath.StripPath(prefab));
			if (prefab.IsEmpty())
				result += string.Format(" none for kind %1 in the %2 catalog", kind, factionKey);
			else if (manager.TrySpawnPrefabToStorage(prefab))
				result += " " + name;
			else
				result += " " + name + "(no room)";
		}

		return "; from the faction catalog:" + result;
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName CatalogGadget(string factionKey, int kind)
	{
		if (!s_mCatalogGadgets)
			s_mCatalogGadgets = new map<string, ResourceName>();

		string key = factionKey + ":" + kind.ToString();
		ResourceName found;
		if (s_mCatalogGadgets.Find(key, found))
			return found;

		SCR_EntityCatalog catalog = QM_FactionCatalogs.GetItemCatalog(factionKey);
		if (catalog)
		{
			array<SCR_EntityCatalogEntry> entries = {};
			catalog.GetEntityList(entries);
			foreach (SCR_EntityCatalogEntry entry : entries)
			{
				if (KindOfPrefab(entry.GetPrefab()) == kind)
				{
					found = entry.GetPrefab();
					break;
				}
			}
		}

		s_mCatalogGadgets.Set(key, found);
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: kits.withoutRoles with roles.enabled off: a player spawned without a QM role gets the automatic base
	//! kit and the all-roles baseKitItems, as a role without its own kit (Apply with role null). Called from
	//! QM_BaseGameMode.OnPlayerSpawnFinalize_S for every spawn; does nothing while roles are on, for a QM role slot
	//! (QM_RoleSlotLoadout applies its kit itself) and for a Game Master possessing a character.
	static void ApplyWithoutRole(IEntity character, int playerId, SCR_SpawnData data, SCR_BasePlayerLoadout loadout)
	{
		QM_Config config = QM_Config.Get();
		if (!character || config.m_bRolesEnabled || !config.m_bKitsWithoutRoles)
			return;

		// As vanilla SCR_BaseGameMode.c:1479: a possessed character keeps its gear
		if (SCR_PossessSpawnData.Cast(data) || QM_RoleSlotLoadout.Cast(loadout))
			return;

		// The host's own character is still drawing its weapon right after the spawn (see QM_RoleService.OnRoleSpawned)
		PlayerController localController = GetGame().GetPlayerController();
		if (localController && localController.GetPlayerId() == playerId)
		{
			GetGame().GetCallqueue().CallLater(ApplyWithoutRoleNow, QM_RoleService.HOST_BASE_KIT_DELAY_MS, false, character, playerId);
			return;
		}

		ApplyWithoutRoleNow(character, playerId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyWithoutRoleNow(IEntity character, int playerId)
	{
		if (!character)
			return;

		string report;
		bool applied = Apply(character, null, playerId, report);
		if (applied)
			QM_Log.Info("Roles", "QM_BaseKit_WithoutRole", string.Format("player %1 spawned without a QM role (%2): %3", playerId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
		else
			QM_Log.Warn("Roles", "QM_BaseKit_WithoutRoleFailed", string.Format("player %1 spawned without a QM role (%2): %3", playerId, FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), report));
	}

	//------------------------------------------------------------------------------------------------
	//! Server, settings page: the base kit items switched on (flags QM_Config.KIT_*) are also switched on for everyone
	//! in arsenal.json, so a deny elsewhere does not take them from the crates (design: "Base kit toggles"). Map and
	//! compass: every catalogued item with SCR_MapGadgetComponent or SCR_CompassComponent; radio: the radio of
	//! baseKitItems (setup page). \return how many items were switched on
	static int AllowKitItems(int flags, int playerId)
	{
		array<ResourceName> prefabs = {};
		if (flags & (QM_Config.KIT_MAP | QM_Config.KIT_COMPASS))
		{
			array<QM_ItemInfo> items = {};
			QM_ItemDatabase.Get().GetItems(items);
			foreach (QM_ItemInfo info : items)
			{
				if (!IsGadgetCategory(info.m_sCategory))
					continue;

				Resource resource = Resource.Load(info.m_sPrefab);
				if (!resource || !resource.IsValid())
					continue;

				IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
				if (!source)
					continue;

				if ((flags & QM_Config.KIT_MAP) && SCR_BaseContainerTools.FindComponentSource(source, SCR_MapGadgetComponent))
					prefabs.Insert(info.m_sPrefab);
				else if ((flags & QM_Config.KIT_COMPASS) && SCR_BaseContainerTools.FindComponentSource(source, SCR_CompassComponent))
					prefabs.Insert(info.m_sPrefab);
			}
		}

		if (flags & QM_Config.KIT_RADIO)
		{
			ResourceName radio = QM_RoleStore.Get().GetBaseKitRadio();
			if (!radio.IsEmpty())
				prefabs.Insert(radio);
		}

		if (prefabs.IsEmpty())
			return 0;

		return QM_ArsenalBrowser.Get().AllowForEveryone_S(prefabs, playerId, "base kit toggles");
	}

	//------------------------------------------------------------------------------------------------
	//! Categories a map or compass can have: not weapons, ammunition, clothing or weapon parts
	protected static bool IsGadgetCategory(string category)
	{
		return category == QM_ItemCategory.MISC || category == QM_ItemCategory.TOOL || category == QM_ItemCategory.RADIO;
	}

	//------------------------------------------------------------------------------------------------
	//! Hand radio or radio backpack (QM_ItemDatabase category radio)
	static bool IsRadio(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		return info && info.m_sCategory == QM_ItemCategory.RADIO;
	}

	//------------------------------------------------------------------------------------------------
	//! baseKitItems from roles.json (QM_RoleStore.GetBaseKitItems), spawned into the storage the inventory picks
	//! (TrySpawnPrefabToStorage, as AddGadget). \return the part of the log report, empty without items
	protected static string AddItems(notnull IEntity character, notnull array<ref QM_BaseKitItem> items)
	{
		if (items.IsEmpty())
			return string.Empty;

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return "; base kit items: no inventory";

		// A saved base kit that brings a map, compass or hand radio keeps it; the list adds no second one
		int carried = KindsCarried(character);
		string result;
		foreach (QM_BaseKitItem item : items)
		{
			if ((KindOfPrefab(item.m_sPrefab) & carried) != 0)
			{
				result += string.Format(" %1 (kit has one)", FilePath.StripExtension(FilePath.StripPath(item.m_sPrefab)));
				continue;
			}

			int added;
			for (int i = 0; i < item.m_iCount; i++)
			{
				if (manager.TrySpawnPrefabToStorage(item.m_sPrefab))
					added++;
			}

			result += string.Format(" %1 %2/%3", FilePath.StripExtension(FilePath.StripPath(item.m_sPrefab)), added, item.m_iCount);
			if (added < item.m_iCount)
			{
				result += "(no room)";
				QM_Log.Warn("Roles", "QM_BaseKit_NoRoom", string.Format("%1: %2 of %3 found no room", FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(character)), item.m_iCount - added, item.m_sPrefab));
			}
		}

		return "; base kit items:" + result;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ApplyKit(notnull IEntity character, QM_Role role, int playerId, int keepKinds, out string report)
	{
		// The base kit is exempt from the inventory guard (the character may already be controlled at this point)
		QM_InventoryGuard.Suspend(playerId);

		QM_BaseKitEntry entry;
		QM_KitProvider kits = QM_SourceRegistry.GetKits();
		if (role && kits)
			entry = kits.GetBaseKit(role, QM_LockerService.GetFactionKey(character));

		if (!entry)
			return ApplyAutomatic(character, keepKinds, report);

		string applyReport;
		// Lenient unless locker.strictApply, as at the locker; the kit's faction was chosen by the provider already
		bool lenient = !QM_Config.Get().m_bLockerStrictApply;
		if (QM_LoadoutApplier.ApplyModel(character, entry.GetGear(), string.Empty, applyReport, playerId, lenient))
		{
			report = string.Format("base kit for %1 from %2: %3", entry.m_sFaction, QM_SourceRegistry.GetSourceId(QM_SourceRegistry.SUBSYSTEM_KITS), applyReport);
			QM_QuickSlots.SendAfterApply(playerId, entry.m_aQuickSlots);
			return true;
		}

		// A kit that does not fit (other character prefab, broken string) must not leave the player with full gear
		string automaticReport;
		bool applied = ApplyAutomatic(character, keepKinds, automaticReport);
		report = string.Format("base kit for %1 from %2 failed (%3), %4", entry.m_sFaction, QM_SourceRegistry.GetSourceId(QM_SourceRegistry.SUBSYSTEM_KITS), applyReport, automaticReport);
		return applied;
	}

	//------------------------------------------------------------------------------------------------
	//! \param keepKinds the soldier's own map, compass and radio to keep (QM_Config.KIT_*); the others go
	protected static bool ApplyAutomatic(notnull IEntity character, int keepKinds, out string report)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
		{
			report = "character has no InventoryStorageManagerComponent";
			return false;
		}

		// GetItems can list an item twice (seen with binoculars and watch), so work on a set
		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		foreach (IEntity listedItem : listed)
		{
			if (listedItem)
				items.Insert(listedItem);
		}

		// Gadgets to keep: the first radio, map and compass of the kinds given (Apply: switched on and not chosen in
		// baseKitItems).
		// They stay where they are if their container stays (vanilla characters carry them in the trousers); otherwise
		// they are spawned again by prefab.
		bool keepRadio = (keepKinds & QM_Config.KIT_RADIO) != 0;
		bool keepMap = (keepKinds & QM_Config.KIT_MAP) != 0;
		bool keepCompass = (keepKinds & QM_Config.KIT_COMPASS) != 0;
		IEntity radio;
		IEntity mapItem;
		IEntity compass;
		foreach (IEntity item : items)
		{
			if (item.FindComponent(BaseLoadoutClothComponent))
				continue;

			if (keepRadio && !radio && item.FindComponent(SCR_RadioComponent))
				radio = item;
			else if (keepMap && !mapItem && item.FindComponent(SCR_MapGadgetComponent))
				mapItem = item;
			else if (keepCompass && !compass && item.FindComponent(SCR_CompassComponent))
				compass = item;
		}

		set<IEntity> keptGadgets = new set<IEntity>();
		array<ResourceName> gadgetPrefabs = {};
		foreach (IEntity gadget : {radio, mapItem, compass})
		{
			if (!gadget)
				continue;

			keptGadgets.Insert(gadget);
			gadgetPrefabs.Insert(SCR_ResourceNameUtils.GetPrefabName(gadget));
		}

		// Items worn on the character, collected first: deleting a container also deletes its contents
		array<IEntity> worn = {};
		foreach (IEntity item : items)
		{
			if (item && ParentOf(item) == character && !keptGadgets.Contains(item))
				worn.Insert(item);
		}

		// Keep the base clothing, delete the rest with everything inside it. Some items refuse deletion
		// (players carry PersonalBelongings_US, which the inventory does not let go); they stay and are listed.
		array<IEntity> keptClothing = {};
		string locked;
		int deleted;
		foreach (IEntity item : worn)
		{
			if (!item)
				continue;

			if (IsBaseClothing(item))
			{
				keptClothing.Insert(item);
				continue;
			}

			if (manager.TryDeleteItem(item))
				deleted++;
			else
				locked += " " + FilePath.StripExtension(FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(item)));
		}

		// Empty the kept clothing (magazines, grenades, bandages in the pockets)
		foreach (IEntity clothing : keptClothing)
		{
			set<BaseInventoryStorageComponent> storages = new set<BaseInventoryStorageComponent>();
			SCR_PlayerArsenalLoadout.FindStorageComponents(clothing, storages);
			foreach (BaseInventoryStorageComponent storage : storages)
			{
				array<InventoryItemComponent> contents = {};
				storage.GetOwnedItems(contents, false);
				foreach (InventoryItemComponent content : contents)
				{
					IEntity contentEntity = content.GetOwner();
					if (!contentEntity || ParentOf(contentEntity) != clothing || keptGadgets.Contains(contentEntity))
						continue;

					if (manager.TryDeleteItem(contentEntity))
						deleted++;
					else
						locked += " " + FilePath.StripExtension(FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(contentEntity)));
				}
			}
		}

		string added;
		foreach (ResourceName gadgetPrefab : gadgetPrefabs)
		{
			added += AddGadget(manager, gadgetPrefab);
		}

		if (locked.IsEmpty())
			locked = " none";

		report = string.Format("automatic base kit: %1 clothing kept, %2 items removed, gadgets:%3, not removable:%4", keptClothing.Count(), deleted, added, locked);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Top, trousers, shoes and identity item (dog tags) stay
	static bool IsBaseClothing(IEntity item)
	{
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(item.FindComponent(BaseLoadoutClothComponent));
		if (!cloth || !cloth.GetAreaType())
			return false;

		LoadoutAreaType area = cloth.GetAreaType();
		return LoadoutJacketArea.Cast(area) || LoadoutPantsArea.Cast(area) || LoadoutBootsArea.Cast(area) || LoadoutIdentityItemArea.Cast(area);
	}

	//------------------------------------------------------------------------------------------------
	//! Deploy menu preview (local entity of the preview world): takes off what the automatic base kit removes, the
	//! base clothing stays with what it carries. As vanilla clears an arsenal loadout's preview
	//! (SCR_LoadoutPreviewComponent.DeleteChildrens, SCR_LoadoutPreviewComponent.c:21-35 and 66).
	static void StripPreview(notnull IEntity character)
	{
		IEntity child = character.GetChildren();
		while (child)
		{
			IEntity sibling = child.GetSibling();
			if (child.FindComponent(InventoryItemComponent) && !IsBaseClothing(child))
				DeletePreviewTree(child);

			child = sibling;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void DeletePreviewTree(IEntity entity)
	{
		IEntity child = entity.GetChildren();
		while (child)
		{
			IEntity sibling = child.GetSibling();
			DeletePreviewTree(child);
			child = sibling;
		}

		if (!entity.IsDeleted())
			delete entity;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the entity owning the storage the item is in, or null
	protected static IEntity ParentOf(IEntity item)
	{
		if (!item)
			return null;

		InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!itemComponent || !itemComponent.GetParentSlot() || !itemComponent.GetParentSlot().GetStorage())
			return null;

		return itemComponent.GetParentSlot().GetStorage().GetOwner();
	}

	//------------------------------------------------------------------------------------------------
	//! Spawns the gadget into the most suitable storage unless the character still has it
	protected static string AddGadget(InventoryStorageManagerComponent manager, ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return string.Empty;

		string name = FilePath.StripExtension(FilePath.StripPath(prefab));
		array<IEntity> items = {};
		manager.GetItems(items);
		foreach (IEntity item : items)
		{
			if (item && SCR_ResourceNameUtils.GetPrefabName(item) == prefab)
				return " " + name;
		}

		if (manager.TrySpawnPrefabToStorage(prefab))
			return " " + name + "(re-added)";

		return " " + name + "(no room)";
	}

	//------------------------------------------------------------------------------------------------
	//! Character labels of a role: its vanillaRole (EEditableEntityLabel, for example ROLE_MEDIC) unlocks the
	//! vanilla specialist actions (SCR_HealSupportStationAction.c:153, SCR_CampaignBuildingBuildUserAction.c:76)
	static void GetRoleLabels(QM_Role role, notnull array<EEditableEntityLabel> outLabels)
	{
		outLabels.Clear();
		if (!role || role.m_sVanillaRole.IsEmpty())
			return;

		int label = typename.StringToEnum(EEditableEntityLabel, role.m_sVanillaRole);
		if (typename.EnumToString(EEditableEntityLabel, label) != role.m_sVanillaRole)
		{
			QM_Log.Warn("Roles", "QM_Config_Invalid", string.Format("role %1: vanillaRole '%2' is not an EEditableEntityLabel", role.m_sId, role.m_sVanillaRole));
			return;
		}

		outLabels.Insert(label);
	}

	//------------------------------------------------------------------------------------------------
	//! Sets the character labels to those of the role (none for a vanilla loadout)
	static void SetRoleLabels(notnull IEntity character, QM_Role role)
	{
		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(character.FindComponent(SCR_EditableCharacterComponent));
		if (!editable)
			return;

		array<EEditableEntityLabel> labels = {};
		GetRoleLabels(role, labels);
		editable.SetCustomCharacterLabels_S(labels);
	}
}
