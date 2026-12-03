//! M4 step 0 probe (design: Arsenal whitelist, Risks and prototype checks). Only active with the startup parameter
//! -qmProbe; logs only, changes nothing, and is removed once step 0 is answered.
//!
//! Questions:
//! 1. Catalog scan: how many arsenal items per faction (native faction arsenal, or a compat mod that adds items to
//!    another faction), how long the scan takes, how many items each faction shares with others.
//! 2. Ammo link: can the magazine well be read from the prefab source of weapons and magazines
//!    (MuzzleComponent / MagazineComponent "MagazineWell", as SCR_BIKIWeaponHelper.c:162 reads it)?
//! 3. Inventory guard: does SCR_InventoryStorageManagerComponent.OnItemAdded (line 531) fire on the server for every
//!    way an item reaches a player (arsenal, ground, body, nested storages, loadout editors)? And how do uncatalogued
//!    items classify by their components alone?
class QM_Probe
{
	protected static int s_iActive = -1;

	//------------------------------------------------------------------------------------------------
	static bool IsActive()
	{
		if (s_iActive < 0)
		{
			string value;
			if (System.GetCLIParam("qmProbe", value))
				s_iActive = 1;
			else
				s_iActive = 0;
		}

		return s_iActive == 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Question 1 and 2, once at game start
	static void ScanCatalogs()
	{
		if (!IsActive())
			return;

		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!catalogs || !factionManager)
		{
			QM_Log.Warn("Probe", "QM_Probe_Catalogs", "no catalog manager or faction manager");
			return;
		}

		int start = System.GetTickCount();

		// prefab -> faction keys that list it ("-" = the non-faction catalogs)
		map<ResourceName, string> owners = new map<ResourceName, string>();
		map<ResourceName, SCR_ArsenalItem> items = new map<ResourceName, SCR_ArsenalItem>();
		array<SCR_ArsenalItem> found = {};

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			catalogs.GetFactionArsenalItems(found, scrFaction);
			Collect(found, scrFaction.GetFactionKey(), owners, items);
			QM_Log.Info("Probe", "QM_Probe_Faction", string.Format("faction %1: %2 arsenal items", scrFaction.GetFactionKey(), found.Count()));
		}

		catalogs.GetArsenalItems(found);
		Collect(found, "-", owners, items);
		QM_Log.Info("Probe", "QM_Probe_Faction", string.Format("non-faction catalogs: %1 arsenal items", found.Count()));

		int scanMs = System.GetTickCount() - start;

		// Types and shared items
		map<int, int> perType = new map<int, int>();
		int shared;
		foreach (ResourceName prefab, SCR_ArsenalItem item : items)
		{
			int type = item.GetItemType();
			perType.Set(type, perType.Get(type) + 1);
			if (owners.Get(prefab).Contains(","))
				shared++;
		}

		string types;
		foreach (int type, int count : perType)
			types += string.Format(" %1=%2", typename.EnumToString(SCR_EArsenalItemType, type), count);

		QM_Log.Info("Probe", "QM_Probe_Catalogs", string.Format("%1 unique prefabs in %2 ms, %3 listed by more than one catalog; types:%4", items.Count(), scanMs, shared, types));

		// Question 2: magazine wells from the prefab sources
		start = System.GetTickCount();
		int weapons;
		int weaponsWithWell;
		int magazines;
		int magazinesWithWell;
		set<string> weaponWells = new set<string>();
		set<string> magazineWells = new set<string>();
		string samples;
		foreach (ResourceName prefab, SCR_ArsenalItem item : items)
		{
			Resource resource = item.GetItemResource();
			if (!resource || !resource.IsValid())
				continue;

			int mode = item.GetItemMode();
			if (mode == SCR_EArsenalItemMode.WEAPON || mode == SCR_EArsenalItemMode.WEAPON_VARIANTS)
			{
				weapons++;
				string wells = WeaponWells(resource);
				if (wells.IsEmpty())
					continue;

				weaponsWithWell++;
				array<string> parts = {};
				wells.Split("+", parts, true);
				foreach (string part : parts)
					weaponWells.Insert(part);

				if (weaponsWithWell <= 5)
					samples += string.Format(" %1=%2", FilePath.StripPath(prefab), wells);
			}
			else if (mode == SCR_EArsenalItemMode.AMMUNITION)
			{
				magazines++;
				string well = MagazineWell(resource);
				if (well.IsEmpty())
					continue;

				magazinesWithWell++;
				magazineWells.Insert(well);
			}
		}

		int matched;
		foreach (string well : weaponWells)
		{
			if (magazineWells.Contains(well))
				matched++;
		}

		QM_Log.Info("Probe", "QM_Probe_Wells", string.Format("%1 ms: weapons %2/%3 with a magazine well, magazines %4/%5 with a well; %6 weapon wells, %7 of them fed by a catalog magazine; samples:%8",
			System.GetTickCount() - start, weaponsWithWell, weapons, magazinesWithWell, magazines, weaponWells.Count(), matched, samples));
	}

	//------------------------------------------------------------------------------------------------
	protected static void Collect(notnull array<SCR_ArsenalItem> found, string ownerKey, notnull map<ResourceName, string> owners, notnull map<ResourceName, SCR_ArsenalItem> items)
	{
		foreach (SCR_ArsenalItem item : found)
		{
			ResourceName prefab = item.GetItemResourceName();
			if (prefab.IsEmpty())
				continue;

			string current;
			if (owners.Find(prefab, current))
			{
				if (!current.Contains(ownerKey))
					owners.Set(prefab, current + "," + ownerKey);
			}
			else
			{
				owners.Insert(prefab, ownerKey);
				items.Insert(prefab, item);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Class names of the magazine wells of all muzzles, joined with "+" (rifle + grenade launcher)
	protected static string WeaponWells(Resource resource)
	{
		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source)
			return string.Empty;

		array<IEntityComponentSource> muzzles = {};
		if (SCR_BaseContainerTools.FindComponentSourcesOfClass(source, BaseMuzzleComponent, true, muzzles) < 1)
			return string.Empty;

		string wells;
		foreach (IEntityComponentSource muzzle : muzzles)
		{
			BaseContainer well = muzzle.GetObject("MagazineWell");
			if (!well)
				continue;

			if (!wells.IsEmpty())
				wells += "+";

			wells += well.GetClassName();
		}

		return wells;
	}

	//------------------------------------------------------------------------------------------------
	protected static string MagazineWell(Resource resource)
	{
		IEntityComponentSource magazine = SCR_BaseContainerTools.FindComponentSource(resource, MagazineComponent);
		if (!magazine)
			return string.Empty;

		BaseContainer well = magazine.GetObject("MagazineWell");
		if (!well)
			return string.Empty;

		return well.GetClassName();
	}

	//------------------------------------------------------------------------------------------------
	//! Question 3: called from the modded inventory manager for every item added to a player's inventory
	static void OnItemAdded(notnull InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage, IEntity item)
	{
		if (!IsActive() || !item)
			return;

		IEntity owner = manager.GetOwner();
		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(owner);
		if (playerId <= 0)
			return;

		string side = "client";
		if (QM_Authority.IsAuthority())
			side = "server";

		string where = "?";
		if (storage)
		{
			where = storage.Type().ToString();
			IEntity storageOwner = storage.GetOwner();
			if (storageOwner && storageOwner != owner)
				where += " of " + FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(storageOwner));
		}

		ResourceName prefab = SCR_ResourceNameUtils.GetPrefabName(item);
		QM_Log.Info("Probe", "QM_Probe_ItemAdded", string.Format("%1, player %2: %3 into %4; catalogs: %5; by components: %6",
			side, playerId, FilePath.StripPath(prefab), where, CatalogsOf(prefab), Classify(item)));
	}

	//------------------------------------------------------------------------------------------------
	//! Faction keys whose item catalog lists the prefab, "-" for the non-faction catalogs, "none" if no catalog does
	protected static string CatalogsOf(ResourceName prefab)
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!catalogs || !factionManager || prefab.IsEmpty())
			return "?";

		string result;
		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			SCR_EntityCatalog catalog = scrFaction.GetFactionEntityCatalogOfType(EEntityCatalogType.ITEM, false);
			if (catalog && catalog.GetEntryWithPrefab(prefab))
				result += scrFaction.GetFactionKey() + " ";
		}

		if (result.IsEmpty())
			return "none";

		return result.Trim();
	}

	//------------------------------------------------------------------------------------------------
	//! What the item is, from its components only (the fallback for items no catalog lists)
	protected static string Classify(notnull IEntity item)
	{
		BaseWeaponComponent weapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));
		if (weapon)
			return "weapon " + typename.EnumToString(EWeaponType, weapon.GetWeaponType());

		BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
		if (magazine)
		{
			string well = "no well";
			if (magazine.GetMagazineWell())
				well = magazine.GetMagazineWell().Type().ToString();

			return "magazine " + well;
		}

		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(item.FindComponent(BaseLoadoutClothComponent));
		if (cloth)
		{
			string area = "no area";
			if (cloth.GetAreaType())
				area = cloth.GetAreaType().Type().ToString();

			return "clothing " + area;
		}

		if (item.FindComponent(BaseRadioComponent))
			return "radio";

		SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (consumable)
			return "consumable " + typename.EnumToString(SCR_EConsumableType, consumable.GetConsumableType());

		return "other";
	}
}
