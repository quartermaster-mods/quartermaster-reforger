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
		array<ref QM_BaseKitItem> items = {};
		QM_RoleStore.Get().GetBaseKitItems(role, QM_LockerService.GetFactionKey(character), items);
		// kits.radio off: no radio at all, also none from baseKitItems (the setup page's radio lives there)
		bool radioOn = QM_Config.Get().m_bKitsRadio;
		bool itemRadio;
		for (int i = items.Count() - 1; i >= 0; i--)
		{
			if (!IsRadio(items[i].m_sPrefab))
				continue;

			if (radioOn)
				itemRadio = true;
			else
				items.Remove(i);
		}

		// A radio in baseKitItems replaces the one the soldier spawned with (automatic kit)
		bool applied = ApplyKit(character, role, playerId, radioOn && !itemRadio, report);
		report += AddItems(character, items);
		if (itemRadio)
			QM_Radio.RetuneAfterLoadout(character, playerId);

		return applied;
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
	protected static bool HasRadio(notnull InventoryStorageManagerComponent manager)
	{
		array<IEntity> items = {};
		manager.GetItems(items);
		foreach (IEntity item : items)
		{
			if (item && item.FindComponent(SCR_RadioComponent) && !item.FindComponent(BaseLoadoutClothComponent))
				return true;
		}

		return false;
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

		// A saved base kit that brings a hand radio keeps it; the list adds no second one
		bool hasRadio = HasRadio(manager);
		string result;
		foreach (QM_BaseKitItem item : items)
		{
			if (hasRadio && IsRadio(item.m_sPrefab))
			{
				result += string.Format(" %1 (kit has a radio)", FilePath.StripExtension(FilePath.StripPath(item.m_sPrefab)));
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
	protected static bool ApplyKit(notnull IEntity character, QM_Role role, int playerId, bool keepRadio, out string report)
	{
		// The base kit is exempt from the inventory guard (the character may already be controlled at this point)
		QM_InventoryGuard.Suspend(playerId);

		QM_BaseKitEntry entry;
		QM_KitProvider kits = QM_SourceRegistry.GetKits();
		if (role && kits)
			entry = kits.GetBaseKit(role, QM_LockerService.GetFactionKey(character));

		if (!entry)
			return ApplyAutomatic(character, keepRadio, report);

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
		bool applied = ApplyAutomatic(character, keepRadio, automaticReport);
		report = string.Format("base kit for %1 from %2 failed (%3), %4", entry.m_sFaction, QM_SourceRegistry.GetSourceId(QM_SourceRegistry.SUBSYSTEM_KITS), applyReport, automaticReport);
		return applied;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ApplyAutomatic(notnull IEntity character, bool keepRadio, out string report)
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

		// Gadgets to keep: the first radio, map and compass, as far as kits.radio, kits.map and kits.compass allow.
		// They stay where they are if their container stays (vanilla characters carry them in the trousers); otherwise
		// they are spawned again by prefab.
		QM_Config config = QM_Config.Get();
		bool keepMap = config.m_bKitsMap;
		bool keepCompass = config.m_bKitsCompass;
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
	protected static bool IsBaseClothing(IEntity item)
	{
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(item.FindComponent(BaseLoadoutClothComponent));
		if (!cloth || !cloth.GetAreaType())
			return false;

		LoadoutAreaType area = cloth.GetAreaType();
		return LoadoutJacketArea.Cast(area) || LoadoutPantsArea.Cast(area) || LoadoutBootsArea.Cast(area) || LoadoutIdentityItemArea.Cast(area);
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
