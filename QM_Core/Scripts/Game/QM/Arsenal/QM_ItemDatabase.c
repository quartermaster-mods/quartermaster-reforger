//! QM item categories (design: Data files, whitelist.json). One string each, as written in whitelist.json.
class QM_ItemCategory
{
	static const string RIFLE = "rifle";
	static const string MG = "mg";
	static const string PISTOL = "pistol";
	static const string LAUNCHER = "launcher";
	static const string SNIPER = "sniper";
	static const string GRENADE = "grenade";
	static const string EXPLOSIVE = "explosive";
	static const string AMMO = "ammo";
	static const string OPTIC = "optic";
	static const string BIPOD = "bipod";
	static const string ATTACHMENT = "attachment";
	static const string UNIFORM = "uniform";
	static const string VEST = "vest";
	static const string HELMET = "helmet";
	static const string BACKPACK = "backpack";
	static const string RADIO = "radio";
	static const string MEDICAL = "medical";
	static const string TOOL = "tool";
	static const string MISC = "misc";

	//! Profile categories only (whitelist.json), never an item's category: the medical items of the IFAK list, and all
	//! medical items (the same as "medical")
	static const string MEDICAL_IFAK = "medical_ifak";
	static const string MEDICAL_MEDIC = "medical_medic";

	//------------------------------------------------------------------------------------------------
	static bool IsKnown(string category)
	{
		if (category == RIFLE || category == MG || category == PISTOL || category == LAUNCHER || category == SNIPER)
			return true;

		if (category == GRENADE || category == EXPLOSIVE || category == AMMO || category == OPTIC || category == BIPOD)
			return true;

		if (category == ATTACHMENT || category == UNIFORM || category == VEST || category == HELMET || category == BACKPACK)
			return true;

		return category == RADIO || category == MEDICAL || category == TOOL || category == MISC;
	}

	//------------------------------------------------------------------------------------------------
	//! Names a whitelist profile may use: the item categories plus medical_ifak and medical_medic
	static bool IsKnownInProfiles(string category)
	{
		return IsKnown(category) || category == MEDICAL_IFAK || category == MEDICAL_MEDIC;
	}
}

//------------------------------------------------------------------------------------------------
//! One item QM knows: its category, the factions whose item catalog lists it, and its magazine wells
class QM_ItemInfo
{
	ResourceName m_sPrefab;
	string m_sCategory;
	//! Faction keys whose item catalog lists the prefab; empty for items no faction catalog lists
	ref array<string> m_aFactions = {};
	//! Weapons: the magazine well class of each muzzle (rifle + grenade launcher); magazines: their own well
	ref array<string> m_aWells = {};
	//! True if any arsenal catalog lists the prefab (faction or general)
	bool m_bCatalogued;
	//! Listed with an arsenal type only its mod knows (QM_ItemDatabase.GetModTypes)
	bool m_bModType;
	//! Hidden from the inventory and not draggable (QM_ItemDatabase.IsHiddenPart): -1 not read yet, 0 no, 1 yes
	int m_iHidden = -1;
}

//------------------------------------------------------------------------------------------------
//! Item database (design: Arsenal whitelist, Item database). Built at runtime from the arsenal catalogs of every
//! faction in the mission, so it covers vanilla and every loaded mod, a mod faction's own arsenal (for example the
//! Bundeswehr mod's) as well as compat mods that add items to another faction. Items no catalog lists are
//! classified on demand from their prefab components (FindOrClassify).
//!
//! Classification:
//! - Catalog entries: arsenal mode AMMUNITION is ammo (belts are typed MACHINE_GUN in the catalogs), otherwise the
//!   arsenal item type (SCR_EArsenalItemType.c:2). WEAPON_ATTACHMENT and EQUIPMENT have no finer type, so those are
//!   told apart by their components.
//! - Components (prefab source): weapon type from WeaponComponent "WeaponType" (Rifle_Base.et:102), magazines by
//!   MagazineComponent, clothing by BaseLoadoutClothComponent, radios by BaseRadioComponent, optics by
//!   BaseSightsComponent, building tools by SCR_CampaignBuildingGadgetToolComponent.
//! - Magazine wells from the prefab source, the way SCR_BIKIWeaponHelper.c:162 reads them; GetMagazineWell() only
//!   works on spawned entities.
class QM_ItemDatabase
{
	//! Pseudo faction key for the general (non-faction) item catalogs
	static const string GENERAL = "-";
	//! All flags of vanilla SCR_EArsenalItemType, 1 << 1 to 1 << 22 (SCR_EArsenalItemType.c:2-26). Check it after every
	//! Reforger update: a new vanilla type would count as one of a mod.
	static const int VANILLA_TYPES = 8388606;

	protected static ref QM_ItemDatabase s_Instance;

	protected ref map<ResourceName, ref QM_ItemInfo> m_mItems = new map<ResourceName, ref QM_ItemInfo>();
	//! Prefabs checked for being a medical kit (arsenal.medicalKits), filled on demand
	protected ref map<ResourceName, bool> m_mMedicalKits = new map<ResourceName, bool>();
	//! GUIDs of a prefab and the prefabs it inherits from, filled on demand (LineageOf)
	protected ref map<string, ref array<string>> m_mLineage = new map<string, ref array<string>>();
	//! Arsenal types of catalogued items that vanilla does not know (GetModTypes)
	protected int m_iModTypes;

	//------------------------------------------------------------------------------------------------
	static QM_ItemDatabase Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_ItemDatabase();
			s_Instance.Build();
		}

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! Arsenal types mods added to SCR_EArsenalItemType and use in a catalog, for example BWAR_PATCHES = 1 << 23 of the
	//! Bundeswehr mod (BWAR_EArsenalItemType.c:3). No vanilla crate lists such a type.
	//! \return the flags, 0 if there are none and before the game started
	static int GetModTypes()
	{
		// Crates ask while the world loads. The catalogs may be incomplete then, and a database built from them would stay
		// so for good: the server builds it in OnGameStart, a client once the player has a character.
		if (!s_Instance && !SCR_PlayerController.GetLocalControlledEntity())
			return 0;

		return Get().m_iModTypes;
	}

	//------------------------------------------------------------------------------------------------
	//! The vanilla arsenal types a crate must list one of to offer an item of this category whose own type is a mod's
	static int CrateTypesOf(string category)
	{
		switch (category)
		{
			case QM_ItemCategory.UNIFORM: return SCR_EArsenalItemType.TORSO | SCR_EArsenalItemType.LEGS | SCR_EArsenalItemType.FOOTWEAR | SCR_EArsenalItemType.HANDWEAR;
			case QM_ItemCategory.VEST: return SCR_EArsenalItemType.VEST_AND_WAIST;
			case QM_ItemCategory.HELMET: return SCR_EArsenalItemType.HEADWEAR;
			case QM_ItemCategory.BACKPACK: return SCR_EArsenalItemType.BACKPACK;
			case QM_ItemCategory.RIFLE: return SCR_EArsenalItemType.RIFLE;
			case QM_ItemCategory.MG: return SCR_EArsenalItemType.MACHINE_GUN;
			case QM_ItemCategory.PISTOL: return SCR_EArsenalItemType.PISTOL;
			case QM_ItemCategory.SNIPER: return SCR_EArsenalItemType.SNIPER_RIFLE;
			case QM_ItemCategory.LAUNCHER: return SCR_EArsenalItemType.ROCKET_LAUNCHER;
			case QM_ItemCategory.AMMO: return SCR_EArsenalItemType.RIFLE | SCR_EArsenalItemType.MACHINE_GUN | SCR_EArsenalItemType.PISTOL | SCR_EArsenalItemType.SNIPER_RIFLE | SCR_EArsenalItemType.ROCKET_LAUNCHER;
			case QM_ItemCategory.GRENADE: return SCR_EArsenalItemType.LETHAL_THROWABLE | SCR_EArsenalItemType.NON_LETHAL_THROWABLE;
			case QM_ItemCategory.EXPLOSIVE: return SCR_EArsenalItemType.EXPLOSIVES;
			case QM_ItemCategory.MEDICAL: return SCR_EArsenalItemType.HEAL;
			case QM_ItemCategory.RADIO: return SCR_EArsenalItemType.RADIO_BACKPACK | SCR_EArsenalItemType.EQUIPMENT;
			case QM_ItemCategory.OPTIC: return SCR_EArsenalItemType.WEAPON_ATTACHMENT;
			case QM_ItemCategory.BIPOD: return SCR_EArsenalItemType.WEAPON_ATTACHMENT;
			case QM_ItemCategory.ATTACHMENT: return SCR_EArsenalItemType.WEAPON_ATTACHMENT;
		}

		return SCR_EArsenalItemType.EQUIPMENT;
	}

	//------------------------------------------------------------------------------------------------
	//! Does a crate with these arsenal types offer the item, although vanilla does not know the item's own type?
	static bool FitsCrateByCategory(ResourceName prefab, int crateTypes)
	{
		QM_ItemInfo info = Get().Find(prefab);
		return info && info.m_bModType && (CrateTypesOf(info.m_sCategory) & crateTypes) != 0;
	}

	//------------------------------------------------------------------------------------------------
	//! The GUID of the prefab, then those of the prefabs it inherits from, nearest first. "allow" and "deny" in
	//! whitelist.json match any of them, so one entry for a parent prefab covers all its children (for example the
	//! animation items of BON Action Animations, all children of AnimationPlayerItem_Base.et). The chain is read as
	//! vanilla does in SCR_PrefabsCacheEditorComponent.IsPrefabInherited (SCR_PrefabsCacheEditorComponent.c:24-31).
	array<string> LineageOf(ResourceName prefab)
	{
		string guid = QM_LoadoutApplier.ToGuid(prefab);
		array<string> lineage;
		if (m_mLineage.Find(guid, lineage))
			return lineage;

		lineage = {guid};
		Resource resource = Resource.Load(prefab);
		if (resource && resource.IsValid())
		{
			IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
			if (source)
				source = source.GetAncestor();

			while (source)
			{
				string ancestor = QM_LoadoutApplier.ToGuid(source.GetResourceName());
				if (!ancestor.IsEmpty() && !lineage.Contains(ancestor))
					lineage.Insert(ancestor);

				source = source.GetAncestor();
			}
		}

		m_mLineage.Set(guid, lineage);
		return lineage;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the item, or null if no catalog lists it and it was not classified yet
	QM_ItemInfo Find(ResourceName prefab)
	{
		return m_mItems.Get(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the item; items no catalog lists are classified from their prefab components and kept
	QM_ItemInfo FindOrClassify(ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return null;

		QM_ItemInfo info = m_mItems.Get(prefab);
		if (info)
			return info;

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		info = new QM_ItemInfo();
		info.m_sPrefab = prefab;
		info.m_sCategory = ClassifySource(resource, info.m_aWells);
		m_mItems.Insert(prefab, info);
		return info;
	}

	//------------------------------------------------------------------------------------------------
	int GetItems(notnull out array<QM_ItemInfo> outItems)
	{
		outItems.Clear();
		foreach (ResourceName prefab, QM_ItemInfo info : m_mItems)
			outItems.Insert(info);

		return outItems.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void Build()
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!catalogs || !factionManager)
		{
			QM_Log.Warn("Arsenal", "QM_Items_Scanned", "no catalog manager or faction manager; the item database stays empty");
			return;
		}

		int start = System.GetTickCount();
		string perFaction;
		array<SCR_ArsenalItem> found = {};

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			catalogs.GetFactionArsenalItems(found, scrFaction);
			AddCatalogItems(found, scrFaction.GetFactionKey());
			perFaction += string.Format(" %1=%2", scrFaction.GetFactionKey(), found.Count());
		}

		catalogs.GetArsenalItems(found);
		AddCatalogItems(found, GENERAL);
		perFaction += string.Format(" general=%1", found.Count());

		// Summary for the admin log: categories, weapons without a known magazine well, unsorted samples
		map<string, int> perCategory = new map<string, int>();
		int weaponsWithoutWell;
		string miscSamples;
		int miscShown;
		foreach (ResourceName prefab, QM_ItemInfo info : m_mItems)
		{
			perCategory.Set(info.m_sCategory, perCategory.Get(info.m_sCategory) + 1);
			if (IsFirearm(info.m_sCategory) && info.m_aWells.IsEmpty())
				weaponsWithoutWell++;

			if (info.m_sCategory == QM_ItemCategory.MISC && miscShown < 8)
			{
				miscSamples += " " + FilePath.StripPath(prefab);
				miscShown++;
			}
		}

		string categories;
		foreach (string category, int count : perCategory)
			categories += string.Format(" %1=%2", category, count);

		QM_Log.Info("Arsenal", "QM_Items_Scanned", string.Format("%1 items from the arsenal catalogs in %2 ms; per faction:%3; categories:%4; firearms without a magazine well: %5; arsenal types added by mods: %7; misc samples:%6",
			m_mItems.Count(), System.GetTickCount() - start, perFaction, categories, weaponsWithoutWell, miscSamples, m_iModTypes));
	}

	//------------------------------------------------------------------------------------------------
	//! Adds the arsenal items of a catalog that is not one of the mission's (QM_FactionCatalogs); they get no faction,
	//! because that faction takes no part in the mission
	void AddForeignCatalog(notnull SCR_EntityCatalog catalog)
	{
		array<SCR_EntityCatalogEntry> entries = {};
		array<SCR_BaseEntityCatalogData> data = {};
		catalog.GetEntityListWithData(SCR_ArsenalItem, entries, data);

		array<SCR_ArsenalItem> items = {};
		foreach (SCR_BaseEntityCatalogData entry : data)
		{
			SCR_ArsenalItem item = SCR_ArsenalItem.Cast(entry);
			if (item)
				items.Insert(item);
		}

		AddCatalogItems(items, GENERAL);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddCatalogItems(notnull array<SCR_ArsenalItem> found, string factionKey)
	{
		foreach (SCR_ArsenalItem item : found)
		{
			ResourceName prefab = item.GetItemResourceName();
			if (prefab.IsEmpty())
				continue;

			QM_ItemInfo info = m_mItems.Get(prefab);
			if (!info)
			{
				info = new QM_ItemInfo();
				info.m_sPrefab = prefab;
				info.m_bCatalogued = true;
				info.m_sCategory = ClassifyCatalogItem(item, info.m_aWells);
				m_mItems.Insert(prefab, info);
			}

			int modTypes = item.GetItemType() & ~VANILLA_TYPES;
			if (modTypes != 0)
			{
				m_iModTypes |= modTypes;
				info.m_bModType = true;
			}

			if (factionKey != GENERAL && !info.m_aFactions.Contains(factionKey))
				info.m_aFactions.Insert(factionKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string ClassifyCatalogItem(notnull SCR_ArsenalItem item, notnull array<string> outWells)
	{
		Resource resource = item.GetItemResource();

		// Belts are typed MACHINE_GUN in the catalogs: the mode tells ammunition apart
		if (item.GetItemMode() == SCR_EArsenalItemMode.AMMUNITION)
		{
			if (resource && resource.IsValid())
				ReadMagazineWell(resource, outWells);

			return QM_ItemCategory.AMMO;
		}

		string category;
		switch (item.GetItemType())
		{
			case SCR_EArsenalItemType.RIFLE: category = QM_ItemCategory.RIFLE; break;
			case SCR_EArsenalItemType.MACHINE_GUN: category = QM_ItemCategory.MG; break;
			case SCR_EArsenalItemType.PISTOL: category = QM_ItemCategory.PISTOL; break;
			case SCR_EArsenalItemType.SNIPER_RIFLE: category = QM_ItemCategory.SNIPER; break;
			case SCR_EArsenalItemType.ROCKET_LAUNCHER: category = QM_ItemCategory.LAUNCHER; break;
			case SCR_EArsenalItemType.LETHAL_THROWABLE: category = QM_ItemCategory.GRENADE; break;
			case SCR_EArsenalItemType.NON_LETHAL_THROWABLE: category = QM_ItemCategory.GRENADE; break;
			case SCR_EArsenalItemType.EXPLOSIVES: category = QM_ItemCategory.EXPLOSIVE; break;
			case SCR_EArsenalItemType.HEAL: category = QM_ItemCategory.MEDICAL; break;
			case SCR_EArsenalItemType.TORSO: category = QM_ItemCategory.UNIFORM; break;
			case SCR_EArsenalItemType.LEGS: category = QM_ItemCategory.UNIFORM; break;
			case SCR_EArsenalItemType.FOOTWEAR: category = QM_ItemCategory.UNIFORM; break;
			case SCR_EArsenalItemType.HANDWEAR: category = QM_ItemCategory.UNIFORM; break;
			case SCR_EArsenalItemType.VEST_AND_WAIST: category = QM_ItemCategory.VEST; break;
			case SCR_EArsenalItemType.HEADWEAR: category = QM_ItemCategory.HELMET; break;
			case SCR_EArsenalItemType.BACKPACK: category = QM_ItemCategory.BACKPACK; break;
			case SCR_EArsenalItemType.RADIO_BACKPACK: category = QM_ItemCategory.RADIO; break;
		}

		if (!resource || !resource.IsValid())
		{
			if (category.IsEmpty())
				return QM_ItemCategory.MISC;

			return category;
		}

		// Hand flares are handguns to the engine; to players they are equipment
		if (category == QM_ItemCategory.PISTOL)
		{
			IEntitySource flareSource = SCR_BaseContainerTools.FindEntitySource(resource);
			if (flareSource && IsFlareSource(flareSource))
				return QM_ItemCategory.MISC;
		}

		// Weapons keep the catalog type but need their magazine wells; attachments and equipment have no finer
		// arsenal type, so their components decide
		if (category.IsEmpty() || IsFirearm(category))
		{
			string fromSource = ClassifySource(resource, outWells);
			// A weapon attachment without sights or bipod type (suppressor, flash hider, grenade launcher) stays an attachment
			if (fromSource == QM_ItemCategory.MISC && item.GetItemType() == SCR_EArsenalItemType.WEAPON_ATTACHMENT)
				return QM_ItemCategory.ATTACHMENT;

			if (category.IsEmpty())
				return fromSource;
		}

		return category;
	}

	//------------------------------------------------------------------------------------------------
	//! True for a hand flare prefab (see IsFlareSource)
	static bool IsHandFlare(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return false;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		return source && IsFlareSource(source);
	}

	//------------------------------------------------------------------------------------------------
	//! Hand flares (M127A1, M195 ...): weapons of type Handgun whose item attributes say CommonItemType "FLARE"
	//! (FlareStarParachute_base.et, attributes of SCR_WeaponAttachmentsStorageComponent)
	protected static bool IsFlareSource(notnull IEntitySource source)
	{
		IEntityComponentSource item = SCR_ComponentHelper.GetInventoryItemComponentSource(source);
		if (!item)
			return false;

		BaseContainer attributes = item.GetObject("Attributes");
		if (!attributes)
			return false;

		string type;
		attributes.Get("CommonItemType", type);
		return type == "FLARE";
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon type from the prefab source, without spawning: BaseWeaponComponent.GetWeaponType
	//! (generated/Weapon/BaseWeaponComponent.c:16) needs an entity. The attribute "WeaponType" (Rifle_Base.et:102)
	//! read as int is the EWeaponType value; self-test QM_SelfTest_WeaponTypes checks it on M16A2, M249, M72A3, M9.
	static int ReadWeaponType(notnull IEntityComponentSource weapon)
	{
		int weaponType;
		weapon.Get("WeaponType", weaponType);
		return weaponType;
	}

	//------------------------------------------------------------------------------------------------
	//! Category from the prefab source alone (items no catalog lists, attachments, equipment)
	protected static string ClassifySource(notnull Resource resource, notnull array<string> outWells)
	{
		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source)
			return QM_ItemCategory.MISC;

		IEntityComponentSource weapon = SCR_BaseContainerTools.FindComponentSource(source, BaseWeaponComponent);
		if (weapon)
		{
			ReadWeaponWells(source, outWells);

			switch (ReadWeaponType(weapon))
			{
				case EWeaponType.WT_RIFLE: return QM_ItemCategory.RIFLE;
				case EWeaponType.WT_MACHINEGUN: return QM_ItemCategory.MG;
				case EWeaponType.WT_SNIPERRIFLE: return QM_ItemCategory.SNIPER;
				case EWeaponType.WT_HANDGUN:
				{
					if (IsFlareSource(source))
						return QM_ItemCategory.MISC;

					return QM_ItemCategory.PISTOL;
				}
				case EWeaponType.WT_ROCKETLAUNCHER: return QM_ItemCategory.LAUNCHER;
				case EWeaponType.WT_GRENADELAUNCHER: return QM_ItemCategory.LAUNCHER;
				case EWeaponType.WT_FRAGGRENADE: return QM_ItemCategory.GRENADE;
				case EWeaponType.WT_SMOKEGRENADE: return QM_ItemCategory.GRENADE;
			}

			return QM_ItemCategory.MISC;
		}

		if (SCR_BaseContainerTools.FindComponentSource(source, MagazineComponent))
		{
			ReadMagazineWell(resource, outWells);
			return QM_ItemCategory.AMMO;
		}

		if (SCR_BaseContainerTools.FindComponentSource(source, BaseRadioComponent))
			return QM_ItemCategory.RADIO;

		if (SCR_BaseContainerTools.FindComponentSource(source, BaseSightsComponent))
			return QM_ItemCategory.OPTIC;

		if (SCR_BaseContainerTools.FindComponentSource(source, SCR_CampaignBuildingGadgetToolComponent))
			return QM_ItemCategory.TOOL;

		if (SCR_BaseContainerTools.FindComponentSource(source, BaseLoadoutClothComponent))
			return QM_ItemCategory.UNIFORM;

		if (IsMedicalSource(source))
			return QM_ItemCategory.MEDICAL;

		if (IsBipodSource(source))
			return QM_ItemCategory.BIPOD;

		return QM_ItemCategory.MISC;
	}

	//------------------------------------------------------------------------------------------------
	//! A loose bipod: a weapon attachment whose attachment type is a bipod rail type, for example
	//! AttachmentRIS1913Bipod (RHS rhs_lt706_harris.et: InventoryItemComponent > Attributes > CustomAttributes >
	//! WeaponAttachmentAttributes (generated/InventorySystem/WeaponAttachmentAttributes.c:12) > AttachmentType). Read from the prefab source (BaseContainer.GetObject and
	//! GetObjectArray as in SCR_ComponentHelper.c:61 and SCR_PrefabPreviewEntity.c:97); the type is matched by name,
	//! because mods define their own bipod types.
	protected static bool IsBipodSource(notnull IEntitySource source)
	{
		IEntityComponentSource item = SCR_BaseContainerTools.FindComponentSource(source, InventoryItemComponent);
		if (!item)
			return false;

		BaseContainer attributes = item.GetObject("Attributes");
		if (!attributes)
			return false;

		BaseContainerList custom = attributes.GetObjectArray("CustomAttributes");
		if (!custom)
			return false;

		for (int i, count = custom.Count(); i < count; i++)
		{
			BaseContainer entry = custom.Get(i);
			if (!entry || !entry.GetClassName().ToType() || !entry.GetClassName().ToType().IsInherited(WeaponAttachmentAttributes))
				continue;

			BaseContainer type = entry.GetObject("AttachmentType");
			if (type && type.GetClassName().Contains("Bipod"))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A medical kit: an item that heals others as a support station (SCR_HealSupportStationComponent,
	//! MedicalKit_01_base.et:77). Checked once per prefab.
	bool IsMedicalKit(ResourceName prefab)
	{
		bool isKit;
		if (m_mMedicalKits.Find(prefab, isKit))
			return isKit;

		Resource resource = Resource.Load(prefab);
		if (resource && resource.IsValid())
		{
			IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
			isKit = source && SCR_BaseContainerTools.FindComponentSource(source, SCR_HealSupportStationComponent);
		}

		m_mMedicalKits.Insert(prefab, isKit);
		return isKit;
	}

	//------------------------------------------------------------------------------------------------
	//! The category the prefab components alone give, as for an item no catalog lists (self-test)
	static string ClassifyFromComponents(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return string.Empty;

		array<string> wells = {};
		return ClassifySource(resource, wells);
	}

	//------------------------------------------------------------------------------------------------
	//! Medical supplies are medical kits or consumables (SCR_ConsumableItemComponent, :10 m_ConsumableEffect): vanilla bandage, morphine,
	//! saline, tourniquet and the ACE Medical items alike. The canteen is a consumable too (Canteen_base.et), with a
	//! stamina effect (SCR_ConsumableFlaskEffect), so that one is not medical. The effect is read from the prefab
	//! source the way EditablePrefabsLabel_CharacterRole.c:195-198 reads it.
	protected static bool IsMedicalSource(notnull IEntitySource source)
	{
		// The medical kit heals others as a support station (MedicalKit_01_base.et:77)
		if (SCR_BaseContainerTools.FindComponentSource(source, SCR_HealSupportStationComponent))
			return true;

		IEntityComponentSource consumable = SCR_BaseContainerTools.FindComponentSource(source, SCR_ConsumableItemComponent);
		if (!consumable)
			return false;

		BaseContainer effect = consumable.GetObject("m_ConsumableEffect");
		if (!effect)
			return false;

		typename effectType = effect.GetClassName().ToType();
		return !effectType || !effectType.IsInherited(SCR_ConsumableFlaskEffect);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFirearm(string category)
	{
		return category == QM_ItemCategory.RIFLE || category == QM_ItemCategory.MG || category == QM_ItemCategory.PISTOL
			|| category == QM_ItemCategory.SNIPER || category == QM_ItemCategory.LAUNCHER;
	}

	//------------------------------------------------------------------------------------------------
	//! A part nobody can move on its own: its item attributes hide it from the inventory and forbid dragging
	//! (SCR_ItemAttributeCollection m_bVisible, m_bDraggable, both "1" by default, SCR_ItemAttributeCollection.c:14-17),
	//! for example the built-in storage of GRS backpacks (GRS_BackpackStorage.et). Read on first use and kept, so the
	//! start-up does not read 2000 prefabs (storage components inherit InventoryItemComponent,
	//! BaseInventoryStorageComponent.c:16).
	static bool IsHiddenPart(notnull QM_ItemInfo info)
	{
		if (info.m_iHidden >= 0)
			return info.m_iHidden == 1;

		info.m_iHidden = 0;
		Resource resource = Resource.Load(info.m_sPrefab);
		if (!resource || !resource.IsValid())
			return false;

		IEntityComponentSource item = SCR_BaseContainerTools.FindComponentSource(resource, InventoryItemComponent);
		if (!item)
			return false;

		BaseContainer attributes = item.GetObject("Attributes");
		if (!attributes)
			return false;

		bool visible = true;
		bool draggable = true;
		attributes.Get("m_bVisible", visible);
		attributes.Get("m_bDraggable", draggable);
		if (!visible && !draggable)
			info.m_iHidden = 1;

		return info.m_iHidden == 1;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadWeaponWells(notnull IEntitySource source, notnull array<string> outWells)
	{
		array<IEntityComponentSource> muzzles = {};
		if (SCR_BaseContainerTools.FindComponentSourcesOfClass(source, BaseMuzzleComponent, true, muzzles) < 1)
			return;

		foreach (IEntityComponentSource muzzle : muzzles)
		{
			BaseContainer well = muzzle.GetObject("MagazineWell");
			if (well && !outWells.Contains(well.GetClassName()))
				outWells.Insert(well.GetClassName());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadMagazineWell(notnull Resource resource, notnull array<string> outWells)
	{
		IEntityComponentSource magazine = SCR_BaseContainerTools.FindComponentSource(resource, MagazineComponent);
		if (!magazine)
			return;

		BaseContainer well = magazine.GetObject("MagazineWell");
		if (well)
			outWells.Insert(well.GetClassName());
	}
}
