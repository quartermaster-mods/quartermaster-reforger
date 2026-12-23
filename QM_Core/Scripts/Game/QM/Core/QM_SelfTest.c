//! Compiled only with the startup parameter -scrDefine QM_SELFTEST (dev servers), so release servers pay
//! nothing for it in the script limits.
#ifdef QM_SELFTEST
//! Development self-test, only active with the startup parameter -qmSelfTest (never on a normal server).
//! Runs the server side of the locker without players: capture a spawned rifleman, store the loadout in
//! loadouts.json, read the file again, compute the Conflict cost and apply the loadout to a spawned MG gunner.
//! Use it with a test profile only: it adds a loadout "SelfTest Rifleman" to that profile's loadouts.json.
class QM_SelfTest
{
	//! A readable vanilla loadout without items (stage 2 drops loadouts whose gear cannot be read)
	protected static const string MINIMAL_LOADOUT = "{\"faction\":\"US\",\"arsenalLoadout\":{\"prefab\":\"26A9756790131354\"}}";
	protected static const ResourceName RIFLEMAN = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	protected static const ResourceName MACHINE_GUNNER = "{1623EA3AEFACA0E4}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_MG.et";

	//! Conflict role prefabs: the grenadier overrides a storage that the light anti-tank soldier does not (failed in the M2 test)
	protected static const ResourceName CAMPAIGN_GRENADIER = "{3E18CC9634468249}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_GL.et";
	protected static const ResourceName CANTEEN = "{630FB4AD4A735264}Prefabs/Items/Equipment/Canteens/Canteen_US_01.et";
	protected static const ResourceName BANDAGE = "{A81F501D3EF6F38E}Prefabs/Items/Medicine/FieldDressing_01/FieldDressing_US_01.et";
	protected static const ResourceName MAP_US = "{922F95F91943F69A}Prefabs/Items/Equipment/Maps/Map_Paper_01/PaperMap_01_folded_US.et";
	protected static const ResourceName COMPASS_SY183 = "{61D4F80E49BF9B12}Prefabs/Items/Equipment/Compass/Compass_SY183.et";
	protected static const ResourceName MEDICAL_KIT = "{AE578EEA4244D41F}Prefabs/Items/Equipment/Kits/MedicalKit_01/MedicalKit_01_US.et";
	//! Vanilla arsenal catalogs: InventoryItems_EntityCatalog_USSR.conf:52/327/1504, _US.conf:115/1036
	protected static const ResourceName USSR_AK74 = "{FA5C25BF66A53DCF}Prefabs/Weapons/Rifles/AK74/Rifle_AK74.et";
	protected static const ResourceName USSR_MAGAZINE = "{0A84AA5A3884176F}Prefabs/Weapons/Magazines/Magazine_545x39_AK_30rnd_Last_5Tracer.et";
	protected static const ResourceName USSR_JACKET = "{9F546CCA2582D16F}Prefabs/Characters/Uniforms/Jacket_M88.et";
	protected static const ResourceName US_M16 = "{3E413771E1834D2F}Prefabs/Weapons/Rifles/M16/Rifle_M16A2.et";
	protected static const ResourceName US_M67 = "{E8F00BF730225B00}Prefabs/Weapons/Grenades/Grenade_M67.et";
	//! MagazineWellUS_UGL (Ammo_Grenade_HE_M406.et:39, as UGL_M203_base.et:101)
	protected static const ResourceName US_40MM_HE = "{5375FA7CB1F68573}Prefabs/Weapons/Ammo/Ammo_Grenade_HE_M406.et";
	protected static const ResourceName US_STANAG = "{2EBF60EF24B108FC}Prefabs/Weapons/Magazines/Magazine_556x45_STANAG_30rnd_M855_Ball.et";
	protected static const ResourceName SALINE = "{00E36F41CA310E2A}Prefabs/Items/Medicine/SalineBag_01/SalineBag_US_01.et";
	//! ACE Medical (only checked when the mod is loaded)
	protected static const ResourceName RHS_HARRIS_BIPOD = "{23D34FB66BBC8BEE}Prefabs/Weapons/Attachments/Bipods/harris_bipod/rhs_lt706_harris.et";
	protected static const ResourceName ACE_EPINEPHRINE = "{5B2FD067D70C1E8F}Prefabs/Items/Medicine/EpinephrineInjection/ACE_Medical_EpinephrineInjection.et";
	protected static const ResourceName ACE_METOPROLOL = "{D0434D5215B54181}Prefabs/Items/Medicine/MetoprololInjection/ACE_Medical_MetoprololInjection.et";
	protected static const ResourceName TOURNIQUET = "{D70216B1B2889129}Prefabs/Items/Medicine/Tourniquet_01/Tourniquet_US_01.et";
	protected static const ResourceName LOCKER = "{5CB9B2942AEB610F}Prefabs/QM_Locker.et";
	protected static const ResourceName EDITABLE_LOCKER = "{6D07179F8B04FB04}PrefabsEditable/QM/E_QM_Locker.et";

	protected static const ResourceName CAMPAIGN_ANTI_TANK = "{9F4976C06FD1C839}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_LAT.et";
	//! Another faction's soldier: a loadout must go on it as on the soldier it was captured on (uniform override)
	protected static const ResourceName CAMPAIGN_USSR_RIFLEMAN = "{9BDC3AC0BDB50019}Prefabs/Characters/Campaign/Final/OPFOR/USSR_Army/Regular/Campaign_USSR_Player_Rifleman.et";

	//------------------------------------------------------------------------------------------------
	static void RunIfRequested()
	{
		string value;
		if (System.GetCLIParam("qmSeedKits", value))
			GetGame().GetCallqueue().CallLater(SeedKits, 2000, false, value);

		if (System.GetCLIParam("qmWeaponSweep", value))
			GetGame().GetCallqueue().CallLater(StartWeaponSweep, 20000, false);

		if (System.GetCLIParam("qmHiddenProbe", value))
			GetGame().GetCallqueue().CallLater(HiddenProbe, 15000, false);

		if (System.GetCLIParam("qmAmmoProbe", value))
			GetGame().GetCallqueue().CallLater(AmmoProbe, 15000, false, value);

		if (!System.GetCLIParam("qmSelfTest", value))
			return;

		QM_Log.Warn("Test", "QM_SelfTest_Start", "-qmSelfTest is set; running the locker self-test in 2 seconds");
		GetGame().GetCallqueue().CallLater(Run, 2000, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Development only (-qmSeedKits US or -qmSeedKits BWAR): captures the role prefabs of the faction and adds them
	//! to loadouts.json as open loadouts, so a test server has kits to page through in the locker menu.
	//! BWAR needs the Bundeswehr mod (59673B087BFF710C).
	protected static void SeedKits(string faction)
	{
		array<string> names;
		array<ResourceName> prefabs;
		if (faction == "BWAR")
		{
			names = {"Rifleman", "Grenadier", "Machine gunner", "Assistant machine gunner", "Anti-tank", "Medic", "Marksman", "Engineer", "Sapper", "Radio operator", "Squad leader", "Rifleman (tropical)"};
			prefabs = {
				"{9A5161184FEEEDBF}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Rifleman.et",
				"{DA758A4FD5998CF3}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Grenadier.et",
				"{D4A48867674F2C88}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_MG.et",
				"{55C787F9CF964831}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_AMG.et",
				"{149BDF6162AB5470}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_AT.et",
				"{6B2DA1277F16C6B7}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Medic.et",
				"{30D1786FC6E2F847}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Marksman.et",
				"{8F41526498108AC4}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Engineer.et",
				"{9585DBF6F55C2FAF}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_Sapper.et",
				"{03E3BE7DC3BDACB7}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_RTO.et",
				"{9AF20C687BF04BF5}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/BWAR_Character_SL.et",
				"{2B099D45A90FAF36}Prefabs/Characters/Factions/BLUFOR/Bundeswehr/Tropen/BWAR_Character_Rifleman_3FT.et"};
		}
		else
		{
			faction = "US";
			names = {"Rifleman", "Automatic rifleman", "Machine gunner", "Anti-tank", "Combat medic", "Radio operator", "Sapper", "Sniper", "Sharpshooter (SF)", "Officer"};
			prefabs = {
				"{C5574DAD3956486C}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_Rifleman.et",
				"{33CDB2B7C3F1EB63}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_AR.et",
				"{61DA6CADADBEFF80}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_MG.et",
				CAMPAIGN_ANTI_TANK,
				"{62A43F371C0CB447}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_CombatMedic.et",
				"{671B4F83DE9956B0}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_RTO.et",
				"{0C37DE09F6CA9385}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_Sapper.et",
				"{E27CC9493BFAF668}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_Sniper.et",
				"{6961F08E41E2A94F}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/GreenBerets/Campaign_US_Player_SF_Sharpshooter.et",
				"{6648BF10EB8790B8}Prefabs/Characters/Campaign/Final/BLUFOR/US_army/Regular/Campaign_US_Player_Officer.et"};
		}

		foreach (int i, ResourceName prefab : prefabs)
		{
			IEntity character = Spawn(prefab, Vector(1175 + i * 3, 2, 3285));
			if (!character)
			{
				QM_Log.Warn("Test", "QM_SeedKits_Failed", "could not spawn " + prefab);
				continue;
			}

			string data = QM_LoadoutApplier.Capture(character);
			QM_Loadout added;
			if (!data.IsEmpty())
				added = QM_LoadoutStore.Get().Add(names[i], faction, prefab, data, {});

			if (added)
				QM_Log.Info("Test", "QM_SeedKits_Added", string.Format("%1 (%2, %3 characters)", names[i], added.m_sId, data.Length()));
			else
				QM_Log.Warn("Test", "QM_SeedKits_Failed", "could not capture or store " + names[i]);

			SCR_EntityHelper.DeleteEntityAndChildren(character);
		}

		QM_LockerService.PushOffers();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Run()
	{
		// A Game Master scenario starts without a playable faction (22_GM_Arland, the group's PvE scenario): open the
		// US faction as a Game Master would and run the cases once QM has published its roles
		if (OpenFactionLikeGameMaster("US"))
		{
			GetGame().GetCallqueue().CallLater(RunAfterFactionOpened, 500, false);
			return;
		}

		RunAll();
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the faction was not playable and was opened now
	protected static bool OpenFactionLikeGameMaster(string factionKey)
	{
		SCR_Faction faction = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey(factionKey));
		if (!faction || faction.IsPlayable())
			return false;

		QM_Log.Info("Test", "QM_SelfTest_OpenFaction", string.Format("%1 is not playable at start (%2 role factions published): opening it as the Game Master does", factionKey, QM_RoleService.CountPublishedFactions()));
		faction.SetIsPlayable(true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RunAfterFactionOpened()
	{
		string result = string.Format("US playable: %1, US roles in the deploy menu: %2", SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey("US")).IsPlayable(), QM_RoleService.IsFactionPublished("US"));
		if (QM_RoleService.IsFactionPublished("US"))
			QM_Log.Info("Test", "QM_SelfTest_FactionOpened", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "faction opened case: " + result);

		RunAll();
	}

	//------------------------------------------------------------------------------------------------
	//! Development only (-qmHiddenProbe): lists every item QM knows whose item attributes are hidden from the inventory
	//! (SCR_ItemAttributeCollection m_bVisible 0, SCR_ItemAttributeCollection.c:17), with draggable and catalogued
	protected static void HiddenProbe()
	{
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		int hidden;
		int catalogued;
		foreach (QM_ItemInfo info : items)
		{
			Resource resource = Resource.Load(info.m_sPrefab);
			if (!resource || !resource.IsValid())
				continue;

			IEntityComponentSource item = SCR_BaseContainerTools.FindComponentSource(resource, InventoryItemComponent);
			if (!item)
				continue;

			BaseContainer attributes = item.GetObject("Attributes");
			bool visible = true;
			bool draggable = true;
			if (attributes)
			{
				attributes.Get("m_bVisible", visible);
				attributes.Get("m_bDraggable", draggable);
			}

			if (visible)
				continue;

			hidden++;
			if (info.m_bCatalogued)
				catalogued++;

			QM_Log.Info("Test", "QM_SelfTest_HiddenProbe", string.Format("hidden: %1 (category %2, draggable %3, catalogued %4, factions %5)", info.m_sPrefab, info.m_sCategory, draggable, info.m_bCatalogued, info.m_aFactions.Count()));
		}

		QM_Log.Info("Test", "QM_SelfTest_HiddenProbe", string.Format("%1 of %2 items hidden from the inventory, %3 of them catalogued", hidden, items.Count(), catalogued));
	}

	//------------------------------------------------------------------------------------------------
	//! Development only (-qmAmmoProbe rifleman): reads the live rules (the server's own arsenal.json, whitelist.json)
	//! and logs, for that profile as US, which test ammo each arsenal.ammo mode allows. Changes nothing: the mode is
	//! set back afterwards.
	protected static void AmmoProbe(string profileId)
	{
		QM_RuleStore store = QM_RuleStore.Get();
		QM_RuleContext context = store.GetContext();
		QM_RuleProfile profile = store.FindProfile(profileId);
		if (!profile)
		{
			QM_Log.Error("Test", "QM_SelfTest_AmmoProbe", "no profile " + profileId + "; loaded: " + store.GetProfileIdList());
			return;
		}

		array<ResourceName> items = {US_STANAG, US_40MM_HE, USSR_MAGAZINE,
			"{262F0D09C4130826}Prefabs/Weapons/Ammo/Ammo_Grenade_HE_VOG25.et",
			"{A6737DA00653A39C}Prefabs/Weapons/Magazines/Box_762x54_PK_100rnd_Ball.et"};
		array<string> modes = {QM_Config.AMMO_ROLE, QM_Config.AMMO_FACTION, QM_Config.AMMO_ALL};
		string before = context.m_sAmmoMode;
		foreach (string mode : modes)
		{
			context.m_sAmmoMode = mode;
			foreach (ResourceName item : items)
			{
				string reason;
				bool allowed = QM_RuleEngine.Evaluate(profile, context, item, reason, "US");
				QM_Log.Info("Test", "QM_SelfTest_AmmoProbe", string.Format("%1 %2: %3 %4 (%5)", profileId, mode, allowed, FilePath.StripPath(item), reason));
			}
		}

		context.m_sAmmoMode = before;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RunAll()
	{
		RunMedicalCase();
		RunMaxCase();
		RunEnemyCase();
		RunAmmoModesCase();
		RunItemRuleSourceCase();
		RunBipodCase();
		RunArsenalSearchCase();
		RunModTypeCase();
		RunStringTableCase();
		RunEditableLockerCase();
		RunSpawnSweepCase();
		RunBuiltInPartsCase();
		RunHiddenPartsCase();
		RunIfakTargetCase();
		RunInheritedAllowCase();
		RunCaptureNameCase();
		RunLongStringCase();
		RunRolesOffCase();
		RunLoadoutFactionsCase();
		RunMessageCase();
		RunWeaponTypeCase();
		RunRepairCase();
		RunBonItemsCase();
		QM_Log.Info("Test", "QM_SelfTest_ItemOrigin", QM_ArsenalBrowser.DescribeOrigins());
		RunRoleCase();
		RunBaseKitCase();
		RunBaseKitItemsCase();
		RunKitTogglesCase();
		RunBaseKitRadioCase();
		RunCapturedBaseKitCase();
		RunLockerRoleFilterCase();
		RunOfferOrderCase();
		RunTakeCheckCase();
		RunLockerSettingsCase();
		RunGmOnlyRoleCase();
		RunCostModeCase();
		RunConfigReloadCase();
		RunSettingsSaveCase();
		RunSettingTableCase();
		RunLoadoutManageCase();
		RunArsenalBrowserCase();
		RunOtherMenuFilterCase();
		RunRoleManagerCase();
		RunRoleManagerFileCase();

		IEntity source = Spawn(RIFLEMAN, Vector(1175, 2, 3275));
		IEntity target = Spawn(MACHINE_GUNNER, Vector(1178, 2, 3275));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not spawn the test characters");
			return;
		}

		string data = QM_LoadoutApplier.Capture(source);
		if (data.IsEmpty())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "capture returned an empty string");
			return;
		}

		RunLoadoutItemsCase(data);

		QM_Loadout added = QM_LoadoutStore.Get().Add("SelfTest Rifleman", "US", SCR_ResourceNameUtils.GetPrefabName(source), data, {"rifleman"});
		if (!added)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not write loadouts.json");
			return;
		}

		// Read the file again, so the escaped loadout string goes through a real write and read
		QM_LoadoutStore.Get().Reload();
		QM_Loadout reloaded;
		array<QM_Loadout> usLoadouts = {};
		QM_LoadoutStore.Get().GetForFaction("US", 1000, usLoadouts);
		foreach (QM_Loadout loadout : usLoadouts)
		{
			if (loadout.m_sId == added.m_sId)
				reloaded = loadout;
		}

		if (!reloaded)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadout %1 is missing after reading the file again", added.m_sId));
			return;
		}

		// The file keeps "gear" only; the vanilla text is no longer written next to it (review 18 December 2026)
		if (!reloaded.m_sData.IsEmpty())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadouts.json still holds the vanilla text next to the gear (%1 characters)", reloaded.m_sData.Length()));
			return;
		}

		// "gear" (stage 2) went through the file as an object and must come back unchanged
		if (!reloaded.m_Gear || !added.GetGear() || reloaded.m_Gear.ToJson() != added.GetGear().ToJson())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadout gear changed in the file round trip (read back: %1)", reloaded.m_Gear != null));
			return;
		}

		if (!reloaded.IsForRole("rifleman") || reloaded.m_aRoles.Count() != 1)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("loadout %1 lost its roles in the file round trip (%2 entries)", reloaded.m_sId, reloaded.m_aRoles.Count()));
			return;
		}

		QM_Log.Info("Test", "QM_SelfTest_RoundTrip", string.Format("loadout %1 survived write and read (%2 characters, roles kept)", reloaded.m_sId, data.Length()));

		SCR_Faction us = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey("US"));
		QM_Log.Info("Test", "QM_SelfTest_Cost", string.Format("vanilla supply cost of the loadout: %1", QM_CostService.ComputeCost(data, us)));

		string report;
		bool applied = QM_LoadoutApplier.ApplyModel(target, reloaded.GetGear(), reloaded.m_sFactions, report);
		QM_Log.Info("Test", "QM_SelfTest_Apply", string.Format("applied to the MG gunner: %1 (%2); the target/actual check follows", applied, report));

		RunCrossPrefabCase(CAMPAIGN_GRENADIER, CAMPAIGN_ANTI_TANK, Vector(1175, 2, 3280));
		RunCrossPrefabCase(CAMPAIGN_GRENADIER, CAMPAIGN_USSR_RIFLEMAN, Vector(1185, 2, 3280));
		RunSlotRemapCase(CAMPAIGN_GRENADIER, Vector(1185, 2, 3280));
		RunMissingItemsCase();
		RunLenientCase(RIFLEMAN, Vector(1190, 2, 3280));
		RunKitWithoutRoleCase(Vector(1195, 2, 3280));
		RunCamoChoicesCase();
		RunCamoOverrideCase();
		RunSetupTimingCase();
		RunApplyTimingCase();
		RunWeaponSlotsCase();

		// Conflict bases get their factions a few seconds after the start
		if (SCR_GameModeCampaign.Cast(GetGame().GetGameMode()))
			GetGame().GetCallqueue().CallLater(RunConflictCostCase, 15000, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Items no catalog lists are classified from their components: medical supplies must come out as medical, the
	//! canteen (a consumable as well) must not. Every catalogued medical item (vanilla and mods such as ACE Medical)
	//! is classified again from its components alone, as if no catalog listed it.
	protected static void RunMedicalCase()
	{
		string bandage = QM_ItemDatabase.ClassifyFromComponents(BANDAGE);
		string tourniquet = QM_ItemDatabase.ClassifyFromComponents(TOURNIQUET);
		string canteen = QM_ItemDatabase.ClassifyFromComponents(CANTEEN);

		int checkedItems;
		string mismatches;
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		foreach (QM_ItemInfo item : items)
		{
			if (item.m_sCategory != QM_ItemCategory.MEDICAL)
				continue;

			checkedItems++;
			string fromComponents = QM_ItemDatabase.ClassifyFromComponents(item.m_sPrefab);
			if (fromComponents != QM_ItemCategory.MEDICAL)
				mismatches += string.Format(" %1=%2", FilePath.StripPath(item.m_sPrefab), fromComponents);
		}

		// arsenal.medicalKits takes out the medical kit and nothing else
		QM_ItemDatabase database = QM_ItemDatabase.Get();
		bool kitFound = database.IsMedicalKit(MEDICAL_KIT) && !database.IsMedicalKit(BANDAGE) && !database.IsMedicalKit(TOURNIQUET);
		QM_RuleContext kitsOff = new QM_RuleContext();
		kitsOff.m_bUnclassifiedAllow = true;
		kitsOff.m_bMedicalKitsAllow = false;
		bool kitRefused = !Allows(null, kitsOff, MEDICAL_KIT) && Allows(null, kitsOff, BANDAGE);

		// IFAK and medic profiles with an IFAK list as the settings page sets it
		QM_RuleContext context = new QM_RuleContext();
		array<ResourceName> ifakPrefabs = {BANDAGE, TOURNIQUET, ACE_EPINEPHRINE};
		foreach (ResourceName ifakPrefab : ifakPrefabs)
			context.m_Ifak.Insert(QM_LoadoutApplier.ToGuid(ifakPrefab));

		QM_RuleProfile ifakProfile = ProfileWith(QM_ItemCategory.MEDICAL_IFAK);
		QM_RuleProfile medicProfile = ProfileWith(QM_ItemCategory.MEDICAL);
		bool ifakRight = Allows(ifakProfile, context, BANDAGE) && Allows(ifakProfile, context, TOURNIQUET)
			&& !Allows(ifakProfile, context, SALINE) && !Allows(ifakProfile, context, MEDICAL_KIT);
		bool medicRight = Allows(medicProfile, context, BANDAGE) && Allows(medicProfile, context, SALINE) && Allows(medicProfile, context, MEDICAL_KIT);
		// Nothing chosen: medical_ifak releases every medical item
		QM_RuleContext ifakAll = new QM_RuleContext();
		ifakAll.m_bIfakAll = true;
		ifakRight = ifakRight && Allows(ifakProfile, ifakAll, SALINE) && Allows(ifakProfile, ifakAll, MEDICAL_KIT);

		string ace = "not loaded";
		Resource aceResource = Resource.Load(ACE_EPINEPHRINE);
		if (aceResource && aceResource.IsValid())
		{
			bool aceRight = Allows(ifakProfile, context, ACE_EPINEPHRINE) && !Allows(ifakProfile, context, ACE_METOPROLOL) && Allows(medicProfile, context, ACE_METOPROLOL);
			ace = string.Format("%1", aceRight);
			ifakRight = ifakRight && aceRight;
		}

		bool passed = bandage == QM_ItemCategory.MEDICAL && tourniquet == QM_ItemCategory.MEDICAL && canteen != QM_ItemCategory.MEDICAL && mismatches.IsEmpty() && kitFound && kitRefused
			&& ifakRight && medicRight;
		string text = string.Format("bandage=%1 tourniquet=%2 canteen=%3; %4 catalogued medical items, from components alone not medical:%5; medical kit recognised alone: %6, refused with medicalKits off (bandage still allowed): %7",
			bandage, tourniquet, canteen, checkedItems, mismatches, kitFound, kitRefused);
		text += string.Format("; medical_ifak (bandage, tourniquet yes; saline, kit no): %1, medical_medic (all): %2, ACE epinephrine in IFAK, metoprolol medic only: %3", ifakRight, medicRight, ace);
		if (passed)
			QM_Log.Info("Test", "QM_SelfTest_Medical", text);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "medical classification: " + text);
	}

	//------------------------------------------------------------------------------------------------
	//! "max": reading from JSON, the highest value of all groups, and counting what a character carries (the magazine
	//! loaded in its rifle included)
	protected static void RunMaxCase()
	{
		IEntity character = Spawn(CAMPAIGN_GRENADIER, Vector(1180, 2, 3285));
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "max case: could not spawn " + CAMPAIGN_GRENADIER);
			return;
		}

		// The magazine loaded in the first weapon, and how many of its prefab GetItems lists alone
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		ResourceName magazinePrefab;
		IEntity loaded;
		foreach (IEntity item : listed)
		{
			if (!item || !items.Insert(item) || loaded)
				continue;

			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));
			if (weapon && weapon.GetCurrentMagazine())
			{
				loaded = weapon.GetCurrentMagazine().GetOwner();
				magazinePrefab = QM_InventoryGuard.PrefabOf(loaded);
			}
		}

		int fromGetItems;
		foreach (IEntity item : items)
		{
			if (QM_InventoryGuard.PrefabOf(item) == magazinePrefab)
				fromGetItems++;
		}

		int carried = QM_RuleEngine.CountCarried(character, magazinePrefab);
		bool loadedListed = items.Contains(loaded);

		// "max" read from JSON; the highest of two groups applies
		JsonLoadContext json = new JsonLoadContext();
		string text = string.Format("{ \"max\": { \"%1\": 2, \"%2\": -1 } }", magazinePrefab, BANDAGE);
		map<string, int> maxA = new map<string, int>();
		bool parsed = json.LoadFromString(text);
		QM_RuleStore.ReadMax(json, "selftest", "a", maxA);
		QM_RuleProfile profile = ProfileWith(QM_ItemCategory.AMMO);
		profile.m_aGroups[0].m_mMax.Copy(maxA);
		QM_RuleGroup other = new QM_RuleGroup();
		other.m_mMax.Set(QM_LoadoutApplier.ToGuid(magazinePrefab), 5);
		profile.m_aGroups.Insert(other);
		string guid = QM_LoadoutApplier.ToGuid(magazinePrefab);
		bool maxRight = maxA.Get(guid) == 2 && !maxA.Contains(QM_LoadoutApplier.ToGuid(BANDAGE)) && profile.MaxOf(guid) == 5
			&& profile.MaxOf(QM_LoadoutApplier.ToGuid(BANDAGE)) == -1;

		bool passed = loaded && carried > 0 && carried >= fromGetItems && (loadedListed || carried == fromGetItems + 1) && parsed && maxRight;
		string result = string.Format("magazine %1: GetItems lists %2 (loaded one listed: %3), CountCarried %4; JSON parsed: %5, max read and highest of groups: %6",
			FilePath.StripPath(magazinePrefab), fromGetItems, loadedListed, carried, parsed, maxRight);
		if (passed)
			QM_Log.Info("Test", "QM_SelfTest_Max", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "max case: " + result);

		SCR_EntityHelper.DeleteEntityAndChildren(character);
	}

	//------------------------------------------------------------------------------------------------
	//! arsenal.enemyWeapons/enemyClothing "block" for a US player: USSR weapons, ammo and uniform denied; US weapons
	//! and grenades allowed; an "allow" naming the prefab wins; with "allow" in the config nothing is blocked
	protected static void RunEnemyCase()
	{
		QM_RuleContext block = new QM_RuleContext();
		block.m_bUnclassifiedAllow = true;
		block.m_bBlockEnemyWeapons = true;
		block.m_bBlockEnemyClothing = true;
		QM_RuleContext open = new QM_RuleContext();
		open.m_bUnclassifiedAllow = true;

		string us = "US";
		string reason;
		bool akDenied = !QM_RuleEngine.Evaluate(null, block, USSR_AK74, reason, us);
		string akReason = reason;
		bool denied = akDenied && !QM_RuleEngine.Evaluate(null, block, USSR_MAGAZINE, reason, us) && !QM_RuleEngine.Evaluate(null, block, USSR_JACKET, reason, us);
		bool allowed = QM_RuleEngine.Evaluate(null, block, US_M16, reason, us) && QM_RuleEngine.Evaluate(null, block, US_M67, reason, us);

		QM_RuleProfile profile = ProfileWith(QM_ItemCategory.RIFLE);
		profile.m_aGroups[0].m_Allow.Insert(QM_LoadoutApplier.ToGuid(USSR_AK74));
		bool allowWins = QM_RuleEngine.Evaluate(profile, block, USSR_AK74, reason, us);
		bool openAllows = QM_RuleEngine.Evaluate(null, open, USSR_AK74, reason, us) && QM_RuleEngine.Evaluate(null, open, USSR_JACKET, reason, us);
		bool ussrOwn = QM_RuleEngine.Evaluate(null, block, USSR_AK74, reason, "USSR");

		bool passed = denied && allowed && allowWins && openAllows && ussrOwn;
		string result = string.Format("US with block: AK74, 5.45 magazine, M88 jacket denied: %1 (%2); M16, M67 allowed: %3; allow in profile wins: %4; config allow lets all pass: %5; USSR keeps its AK74: %6",
			denied, akReason, allowed, allowWins, openAllows, ussrOwn);
		if (passed)
			QM_Log.Info("Test", "QM_SelfTest_Enemy", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "enemy case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! arsenal.ammo (Ben, 18 December 2026) with a pistol-only profile (derived ammo) and enemyWeapons=block, US:
	//! role: 40 mm and STANAG denied; faction (the faction's wells hold the M203 well): 40 mm allowed, STANAG not, a
	//! deny on the 40 mm wins, the USSR magazine stays blocked; carried: the grenadier's M16 with M203 releases 40 mm,
	//! the anti-tank soldier's M16 does not, the deny wins; all: STANAG and the USSR magazine allowed, the deny wins,
	//! the AK74 itself stays blocked
	protected static void RunAmmoModesCase()
	{
		QM_RuleProfile profile = ProfileWith(QM_ItemCategory.PISTOL);
		profile.m_bDerivedAmmo = true;
		QM_RuleProfile denying = ProfileWith(QM_ItemCategory.PISTOL);
		denying.m_sId = "selftest_ammo_deny";
		denying.m_bDerivedAmmo = true;
		denying.m_Deny.Insert(QM_LoadoutApplier.ToGuid(US_40MM_HE));

		QM_RuleContext context = new QM_RuleContext();
		context.m_bUnclassifiedAllow = true;
		context.m_bBlockEnemyWeapons = true;
		set<string> usWells = new set<string>();
		usWells.Insert("MagazineWellUS_UGL");
		context.m_FactionWells.Set("US", usWells);
		string us = "US";
		string reason;

		context.m_sAmmoMode = QM_Config.AMMO_ROLE;
		bool role = !QM_RuleEngine.Evaluate(profile, context, US_40MM_HE, reason, us) && !QM_RuleEngine.Evaluate(profile, context, US_STANAG, reason, us);

		context.m_sAmmoMode = QM_Config.AMMO_FACTION;
		bool faction = QM_RuleEngine.Evaluate(profile, context, US_40MM_HE, reason, us) && !QM_RuleEngine.Evaluate(profile, context, US_STANAG, reason, us)
			&& !QM_RuleEngine.Evaluate(denying, context, US_40MM_HE, reason, us) && !QM_RuleEngine.Evaluate(profile, context, USSR_MAGAZINE, reason, us);

		IEntity grenadier = Spawn(CAMPAIGN_GRENADIER, Vector(1180, 2, 3290));
		IEntity antiTank = Spawn(CAMPAIGN_ANTI_TANK, Vector(1182, 2, 3290));
		context.m_sAmmoMode = QM_Config.AMMO_CARRIED;
		string grenadierWells;
		bool carried;
		if (grenadier && antiTank)
		{
			foreach (string well : QM_RuleEngine.CarriedWells(grenadier))
				grenadierWells += well + " ";

			bool evaluateRefuses = !QM_RuleEngine.Evaluate(profile, context, US_40MM_HE, reason, us);
			bool grenadierAllowed = QM_RuleEngine.AllowsForCarried(profile, context, US_40MM_HE, us, grenadier);
			bool antiTankAllowed = QM_RuleEngine.AllowsForCarried(profile, context, US_40MM_HE, us, antiTank);
			bool denyAllowed = QM_RuleEngine.AllowsForCarried(denying, context, US_40MM_HE, us, grenadier);
			carried = evaluateRefuses && grenadierAllowed && !antiTankAllowed && !denyAllowed;
			grenadierWells += string.Format("; Evaluate refuses %1, grenadier %2, anti-tank %3, deny %4", evaluateRefuses, grenadierAllowed, antiTankAllowed, denyAllowed);
		}

		// arsenal.enemyWeapons "pickup": the guard lets a US player's picked-up AK74 and its magazines pass, not US ammo
		bool enemyPickup = grenadier && QM_RuleEngine.IsEnemyWeaponOrAmmo(grenadier, USSR_AK74) && QM_RuleEngine.IsEnemyWeaponOrAmmo(grenadier, USSR_MAGAZINE)
			&& !QM_RuleEngine.IsEnemyWeaponOrAmmo(grenadier, US_STANAG);

		SCR_EntityHelper.DeleteEntityAndChildren(grenadier);
		SCR_EntityHelper.DeleteEntityAndChildren(antiTank);

		context.m_sAmmoMode = QM_Config.AMMO_ALL;
		bool all = QM_RuleEngine.Evaluate(profile, context, US_STANAG, reason, us) && QM_RuleEngine.Evaluate(profile, context, USSR_MAGAZINE, reason, us)
			&& !QM_RuleEngine.Evaluate(denying, context, US_40MM_HE, reason, us) && !QM_RuleEngine.Evaluate(profile, context, USSR_AK74, reason, us);

		// Without a profile (QM roles off): own role and whole faction change nothing; carried narrows to the own
		// faction's ammo plus carried weapons (a picked-up AK74, here a USSR rifleman asked as US); all lifts the block
		QM_RuleContext open = new QM_RuleContext();
		open.m_bUnclassifiedAllow = true;
		open.m_bNoProfileUnclassifiedAllow = true;
		open.m_sAmmoMode = QM_Config.AMMO_ROLE;
		bool noRole = QM_RuleEngine.Evaluate(null, open, USSR_MAGAZINE, reason, us);
		open.m_sAmmoMode = QM_Config.AMMO_FACTION;
		bool noFactionOpen = QM_RuleEngine.Evaluate(null, open, USSR_MAGAZINE, reason, us);
		string factionReason = reason;
		context.m_sAmmoMode = QM_Config.AMMO_FACTION;
		bool noFactionBlocked = !QM_RuleEngine.Evaluate(null, context, USSR_MAGAZINE, reason, us);
		bool noFaction = noFactionOpen && noFactionBlocked;
		open.m_sAmmoMode = QM_Config.AMMO_CARRIED;
		bool noCarried = QM_RuleEngine.Evaluate(null, open, US_STANAG, reason, us) && QM_RuleEngine.Evaluate(null, open, US_40MM_HE, reason, us)
			&& !QM_RuleEngine.Evaluate(null, open, USSR_MAGAZINE, reason, us);
		string carriedReason = reason;
		IEntity ussrRifleman = Spawn(CAMPAIGN_USSR_RIFLEMAN, Vector(1184, 2, 3290));
		noCarried = noCarried && ussrRifleman && QM_RuleEngine.AllowsForCarried(null, open, USSR_MAGAZINE, us, ussrRifleman);
		SCR_EntityHelper.DeleteEntityAndChildren(ussrRifleman);
		context.m_sAmmoMode = QM_Config.AMMO_ALL;
		bool noAll = QM_RuleEngine.Evaluate(null, context, USSR_MAGAZINE, reason, us) && !QM_RuleEngine.Evaluate(null, context, USSR_AK74, reason, us);
		bool noProfile = noRole && noFaction && noCarried && noAll;

		// Information: the wells the server builds for US from the real role catalog
		string factionWells;
		foreach (string usWell : QM_RuleEngine.FactionWellsOf(us))
			factionWells += usWell + " ";

		string result = string.Format("role %1, faction %2, carried %3 (grenadier wells: %4), all %5; without profile: role %6, faction %7, carried %8 (%9)",
			role, faction, carried, grenadierWells, all, noRole, noFaction, noCarried, carriedReason);
		result += string.Format(", all %1 (faction: open %3 '%4', blocked %5); US faction wells from roles: %2", noAll, factionWells, noFactionOpen, factionReason, noFactionBlocked);
		result += string.Format("; enemyWeapons pickup %1", enemyPickup);
		if (role && faction && carried && all && noProfile && enemyPickup)
			QM_Log.Info("Test", "QM_SelfTest_AmmoModes", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "ammo modes: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! sources.itemRules: QM's own provider by default; a registered provider takes over when named; a named but
	//! missing one falls back as sources.itemRuleFallback says (lockAll refuses an M16, unfiltered lets it pass,
	//! qm uses whitelist.json). The config is restored afterwards.
	protected static void RunItemRuleSourceCase()
	{
		QM_Config config = QM_Config.Get();
		string source = config.m_sSourceItemRules;
		string fallback = config.m_sItemRuleFallback;
		QM_RuleContext context = new QM_RuleContext();
		context.m_bUnclassifiedAllow = true;
		string reason;

		QM_SourceRegistry.ClearResolved();
		bool ownDefault = QM_OwnItemRuleProvider.Cast(QM_SourceRegistry.GetItemRules()) != null;

		QM_SelfTestItemRuleProvider test = new QM_SelfTestItemRuleProvider();
		QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_ITEM_RULES, "selftest", test);
		config.SetSettingText("sources.itemRules", "selftest");
		QM_SourceRegistry.ClearResolved();
		QM_RuleProfile provided = QM_RuleEngine.ProfileOf(-1, "US");
		bool providerUsed = provided == test.m_Profile && !QM_RuleEngine.Evaluate(provided, context, US_M16, reason, "US") && QM_RuleEngine.Evaluate(provided, context, US_M67, reason, "US");

		config.SetSettingText("sources.itemRules", "missing");
		config.SetSettingText("sources.itemRuleFallback", QM_Config.ITEM_RULE_FALLBACK_LOCK_ALL);
		QM_SourceRegistry.ClearResolved();
		QM_RuleProfile locked = QM_RuleEngine.ProfileOf(-1, "US");
		bool lockAll = locked && !QM_RuleEngine.Evaluate(locked, context, US_M16, reason, "US") && !QM_RuleEngine.Evaluate(locked, context, US_M67, reason, "US");

		config.SetSettingText("sources.itemRuleFallback", QM_Config.ITEM_RULE_FALLBACK_UNFILTERED);
		bool unfiltered = QM_RuleEngine.ProfileOf(-1, "US") == null;

		config.SetSettingText("sources.itemRuleFallback", QM_Config.ITEM_RULE_FALLBACK_QM);
		QM_SourceRegistry.ClearResolved();
		bool qmFallback = QM_OwnItemRuleProvider.Cast(QM_SourceRegistry.GetItemRules()) != null;

		config.SetSettingText("sources.itemRules", source);
		config.SetSettingText("sources.itemRuleFallback", fallback);
		QM_SourceRegistry.ClearResolved();

		bool passed = ownDefault && providerUsed && lockAll && unfiltered && qmFallback;
		string result = string.Format("own provider by default: %1; registered provider used (M16 refused, M67 allowed): %2; missing source, lockAll refuses M16 and M67: %3; unfiltered gives no profile: %4; qm falls back to whitelist.json: %5",
			ownDefault, providerUsed, lockAll, unfiltered, qmFallback);
		if (passed)
			QM_Log.Info("Test", "QM_SelfTest_ItemRuleSource", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "item rule source case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! The runtime string table is loaded (QM_Core/Language/qm_localization.<lang>.conf, registered in addon.gproj):
	//! a key translates through the table, not through the English fallback in QM_Text
	protected static void RunStringTableCase()
	{
		string key = "#QM_Locker_Title";
		string text = WidgetManager.Translate(key);
		// A vanilla key as reference: does the server translate at all?
		string medicText = WidgetManager.Translate("#AR-Role_Medic");
		string result = string.Format("'%1' translates to '%2'; vanilla '#AR-Role_Medic' to '%3'", key, text, medicText);
		if (!text.IsEmpty() && text != key)
			QM_Log.Info("Test", "QM_SelfTest_StringTable", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "string table case: " + result + ", the table is not loaded");
	}

	//------------------------------------------------------------------------------------------------
	//! The Game Master's locker loads on the server with an editable entity component, which the server requires
	//! before it places a prefab (SCR_PlacingEditorComponent.c:438-445), and the content browser reads its UI info
	//! (SCR_ContentBrowserEditorComponent.c:1486)
	protected static void RunEditableLockerCase()
	{
		Resource resource = Resource.Load(EDITABLE_LOCKER);
		bool loaded = resource && resource.IsValid();
		bool editable = loaded && SCR_EditableEntityComponentClass.GetEditableEntitySource(resource);
		SCR_EditableEntityUIInfo info = SCR_EditableEntityUIInfo.ExtractEditableUIInfoFromPrefab(EDITABLE_LOCKER);
		string name;
		if (info)
			name = WidgetManager.Translate(info.GetName());

		string result = string.Format("loaded: %1, editable component: %2, name in the content browser: '%3'", loaded, editable, name);
		if (loaded && editable && !name.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_EditableLocker", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "editable locker case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Locker role filter (QM_LockerService.IsOffered) for a player without a QM role and without GM rights
	//! (player ID 0), under the locker.showLoadouts and locker.rolelessSeeAll combinations
	protected static void RunLockerRoleFilterCase()
	{
		QM_Config config = QM_Config.Get();
		string savedShow = config.m_sLockerShowLoadouts;
		bool savedRoleless = config.m_bLockerRolelessSeeAll;
		bool savedAssign = config.m_bLockerTakeAssignsRole;
		config.SetSettingBool("locker.takeAssignsRole", false);

		QM_Loadout open = new QM_Loadout();
		QM_Loadout grenadier = new QM_Loadout();
		grenadier.m_aRoles.Insert("gl");

		string failures;
		config.SetSettingText("locker.showLoadouts", "role");
		config.SetSettingBool("locker.rolelessSeeAll", true);
		failures += ExpectOffered("open, role/rolelessSeeAll", open, true);
		failures += ExpectOffered("gl, role/rolelessSeeAll", grenadier, true);

		config.SetSettingBool("locker.rolelessSeeAll", false);
		failures += ExpectOffered("open, role", open, true);
		failures += ExpectOffered("gl, role", grenadier, false);

		config.SetSettingText("locker.showLoadouts", "all");
		failures += ExpectOffered("gl, all", grenadier, true);

		config.SetSettingText("locker.showLoadouts", savedShow);
		config.SetSettingBool("locker.rolelessSeeAll", savedRoleless);
		config.SetSettingBool("locker.takeAssignsRole", savedAssign);

		if (failures.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_LockerRoles", "role filter: 5 of 5 combinations as expected");
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "locker role filter:" + failures);
	}

	//------------------------------------------------------------------------------------------------
	//! Offer order: the role's loadouts first, the rest in file order, cut to the slot count
	protected static void RunOfferOrderCase()
	{
		// The arrays of OrderOffer hold weak references; this one keeps the test loadouts alive
		array<ref QM_Loadout> keep = {};
		array<QM_Loadout> offered = {};
		array<string> roles = {"rifleman", "", "gl", "mg", "gl"};
		foreach (int i, string role : roles)
		{
			QM_Loadout loadout = new QM_Loadout();
			loadout.m_sId = "order_" + i;
			if (!role.IsEmpty())
				loadout.m_aRoles.Insert(role);

			keep.Insert(loadout);
			offered.Insert(loadout);
		}

		array<QM_Loadout> result = {};
		QM_LockerService.OrderOffer(offered, "gl", 3, result);
		string gl = JoinIds(result);
		QM_LockerService.OrderOffer(offered, "", 12, result);
		string roleless = JoinIds(result);

		string text = string.Format("gl with 3 slots: %1 (expected order_2 order_4 order_0); no role: %2 (file order)", gl, roleless);
		if (gl == "order_2 order_4 order_0" && roleless == "order_0 order_1 order_2 order_3 order_4")
			QM_Log.Info("Test", "QM_SelfTest_OfferOrder", text);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "offer order: " + text);
	}

	//------------------------------------------------------------------------------------------------
	//! Locker menu and "Take loadout" actions: a take is only done when the slot still holds the loadout the player saw
	protected static void RunTakeCheckCase()
	{
		array<ref QM_Loadout> keep = {};
		array<QM_Loadout> offer = {};
		array<string> names = {"GrpFhr", "Schuetze"};
		foreach (int i, string name : names)
		{
			QM_Loadout loadout = new QM_Loadout();
			loadout.m_sId = "take_" + i;
			loadout.m_sName = name;
			keep.Insert(loadout);
			offer.Insert(loadout);
		}

		bool same = QM_LockerService.OfferMatches(offer, 1, "Schuetze", "take_1");
		bool noId = QM_LockerService.OfferMatches(offer, 1, "Schuetze", string.Empty);
		bool otherName = QM_LockerService.OfferMatches(offer, 1, "GrpFhr", "take_1");
		bool otherId = QM_LockerService.OfferMatches(offer, 1, "Schuetze", "take_0");
		bool outside = QM_LockerService.OfferMatches(offer, 2, "Schuetze", string.Empty);

		string text = string.Format("same %1, without ID %2, other name %3, other ID %4, slot outside %5 (expected true true false false false)", same, noId, otherName, otherId, outside);
		if (same && noId && !otherName && !otherId && !outside)
			QM_Log.Info("Test", "QM_SelfTest_TakeCheck", text);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "take check: " + text);
	}

	//------------------------------------------------------------------------------------------------
	//! Measures what the QM setup page and "Save and close" cost on the server, step by step (Fsch, 11 December 2026:
	//! frames of about 290 ms when the page opened and when it was saved). Information only, no pass or fail.
	protected static void RunSetupTimingCase()
	{
		array<Faction> factions = {};
		QM_LockerEditorAttributes.GetFactions(factions);
		int count = Math.Min(factions.Count(), 6);

		string passes;
		for (int pass = 0; pass < 2; pass++)
		{
			int start = System.GetTickCount();
			int sets;
			for (int i = 0; i < count; i++)
			{
				SCR_Faction faction = SCR_Faction.Cast(factions[i]);
				if (!faction)
					continue;

				array<string> sources = {};
				QM_SetupEditorAttributes.GetCamoSources(faction, sources);
				array<string> values = {};
				array<string> names = {};
				foreach (string source : sources)
					sets += QM_SetupEditorAttributes.GetCamoSets(faction.GetFactionKey(), source, values, names);
			}

			passes += string.Format(" page pass %1: %2 ms (%3 factions, %4 sets);", pass + 1, System.GetTickCount() - start, count, sets);
		}

		int t = System.GetTickCount();
		array<ResourceName> radioList = {};
		QM_SetupEditorAttributes.GetRadios(radioList);
		int radios = System.GetTickCount() - t;
		t = System.GetTickCount();
		QM_SetupEditorAttributes.LoadList();
		int list1 = System.GetTickCount() - t;
		t = System.GetTickCount();
		QM_SetupEditorAttributes.LoadList();
		int list2 = System.GetTickCount() - t;
		passes += string.Format(" radios %1 ms (%2); LoadList %3 ms, again %4 ms;", radios, radioList.Count(), list1, list2);

		t = System.GetTickCount();
		string refused;
		QM_ConfigReload.ReloadAll_S(0, refused, false);
		int reload = System.GetTickCount() - t;

		t = System.GetTickCount();
		QM_SourceRegistry.ClearResolved();
		QM_SpawnService.Reload();
		int spawn = System.GetTickCount() - t;

		t = System.GetTickCount();
		QM_Radio.Init();
		int radio = System.GetTickCount() - t;

		t = System.GetTickCount();
		QM_RuleStore.Get().ResetContext();
		int rules = System.GetTickCount() - t;

		t = System.GetTickCount();
		QM_RoleService.PublishRoles();
		int roles = System.GetTickCount() - t;

		QM_Log.Info("Test", "QM_SelfTest_SetupTiming", string.Format("%1 reload files %2 ms, spawn %3 ms, radio %4 ms, rules %5 ms, roles %6 ms", passes, reload, spawn, radio, rules, roles));
	}

	//------------------------------------------------------------------------------------------------
	//! Measures the biggest US loadout of the profile on a rifleman: apply, capture and the faction's offer.
	//! Information only (Fsch, 11 December 2026: a frame of 114 ms when GrpFhr with 137 items was taken).
	//! Weapon attachments whose saved slot number points elsewhere (mods add slots and renumber them: the M16's flash
	//! hider in slot 4 on vanilla, slot 10 on the Fsch modset). The model carries the attachment type; apply 1 finds
	//! the slot that holds the default flash hider, apply 2 (default removed first) the slot that takes its type.
	protected static void RunWeaponSlotsCase()
	{
		IEntity source = Spawn(RIFLEMAN, Vector(1209, 2, 3280));
		IEntity target = Spawn(RIFLEMAN, Vector(1212, 2, 3280));
		IEntity bare = Spawn(RIFLEMAN, Vector(1215, 2, 3280));
		if (!source || !target || !bare)
			return;

		string text;
		QM_LoadoutModel model = QM_LoadoutModel.Capture(source, text);
		QM_LoadoutNode hider = FindNode(model.m_Root, "FlashHider");
		if (!hider)
		{
			QM_Log.Info("Test", "QM_SelfTest_WeaponSlots", "no flash hider on the rifleman's weapon, not checked");
			return;
		}

		int realSlot = hider.m_iSlot;
		string attach = hider.m_sAttach;
		hider.m_iSlot = 50;

		// Apply 1: the target's weapon still holds its default flash hider
		string report;
		bool applied = QM_LoadoutApplier.ApplyModel(target, model, "US", report, 0, true);
		QM_LoadoutNode after = FindNode(QM_LoadoutModel.Capture(target, text).m_Root, "FlashHider");
		bool kept = applied && after && after.m_iSlot == realSlot;

		// Apply 2: the default is deleted first, so only the attachment type leads to the slot
		IEntity bareHider = FindEntity(bare, hider.m_sPrefab);
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(bare.FindComponent(SCR_InventoryStorageManagerComponent));
		bool deleted = bareHider && manager && manager.TryDeleteItem(bareHider);
		bool appliedBare = QM_LoadoutApplier.ApplyModel(bare, model, "US", report, 0, true);
		QM_LoadoutNode afterBare = FindNode(QM_LoadoutModel.Capture(bare, text).m_Root, "FlashHider");
		bool byType = deleted && appliedBare && afterBare && afterBare.m_iSlot == realSlot;

		string result = string.Format("type '%1'; saved in slot 50: kept in its slot %2: %3, found by type after removing it: %4 (deleted %5)", attach, realSlot, kept, byType, deleted);
		if (kept && byType && !attach.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_WeaponSlots", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "weapon slots case: " + result + " (" + report + ")");
	}

	//================================================================================================
	// Weapon sweep (-qmWeaponSweep): every rifle, machine gun and sniper rifle of the modset with its default
	// attachments, saved slot numbers rotated among the attachments, applied to a fresh rifleman
	//================================================================================================
	protected static ref array<ResourceName> s_aSweepWeapons;
	protected static int s_iSweepIndex;
	protected static int s_iSweepOk;
	protected static int s_iSweepFailed;
	protected static int s_iSweepRefused;
	protected static int s_iSweepNoAttachments;
	protected static int s_iSweepNoType;
	protected static const int SWEEP_BATCH = 10;

	//------------------------------------------------------------------------------------------------
	protected static void StartWeaponSweep()
	{
		s_aSweepWeapons = {};
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		foreach (QM_ItemInfo info : items)
		{
			if (info.m_sCategory == QM_ItemCategory.RIFLE || info.m_sCategory == QM_ItemCategory.MG || info.m_sCategory == QM_ItemCategory.SNIPER)
				s_aSweepWeapons.Insert(info.m_sPrefab);
		}

		// Extra weapons of mods whose factions the scenario lacks: one "{GUID}path" per line
		// (FileHandle.ReadLine as in SCR_FileIOHelper.c:285)
		int extra;
		FileHandle file = FileIO.OpenFile(QM_Paths.DIRECTORY + "/sweep.txt", FileMode.READ);
		if (file)
		{
			string line;
			while (file.ReadLine(line) > -1)
			{
				line = line.Trim();
				if (!line.IsEmpty() && s_aSweepWeapons.Find(line) == -1)
				{
					s_aSweepWeapons.Insert(line);
					extra++;
				}
			}

			file.Close();
		}

		QM_Log.Info("Test", "QM_Sweep_Start", string.Format("%1 weapons (%2 from sweep.txt)", s_aSweepWeapons.Count(), extra));
		GetGame().GetCallqueue().CallLater(SweepBatch, 100, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SweepBatch()
	{
		for (int n = 0; n < SWEEP_BATCH && s_iSweepIndex < s_aSweepWeapons.Count(); n++)
		{
			SweepWeapon(s_aSweepWeapons[s_iSweepIndex]);
			s_iSweepIndex++;
		}

		if (s_iSweepIndex < s_aSweepWeapons.Count())
		{
			GetGame().GetCallqueue().CallLater(SweepBatch, 50, false);
			return;
		}

		QM_Log.Info("Test", "QM_Sweep_Done", string.Format("%1 weapons: %2 ok, %3 failed, %4 refused by the rifleman, %5 without attachments; %6 attachments without a type", s_aSweepWeapons.Count(), s_iSweepOk, s_iSweepFailed, s_iSweepRefused, s_iSweepNoAttachments, s_iSweepNoType));
	}

	//------------------------------------------------------------------------------------------------
	protected static void SweepWeapon(ResourceName weapon)
	{
		IEntity source = Spawn(RIFLEMAN, Vector(1300, 2, 3300));
		IEntity target = Spawn(RIFLEMAN, Vector(1303, 2, 3300));
		if (!source || !target)
			return;

		SweepCompare(source, target, weapon);
		SCR_EntityHelper.DeleteEntityAndChildren(source);
		SCR_EntityHelper.DeleteEntityAndChildren(target);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SweepCompare(notnull IEntity source, notnull IEntity target, ResourceName weapon)
	{
		string name = FilePath.StripPath(weapon);
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(source.FindComponent(SCR_InventoryStorageManagerComponent));
		EquipedWeaponStorageComponent weapons = EquipedWeaponStorageComponent.Cast(source.FindComponent(EquipedWeaponStorageComponent));
		if (!manager || !weapons)
			return;

		IEntity rifle = weapons.Get(0);
		if (rifle)
			manager.TryDeleteItem(rifle);

		if (!manager.TrySpawnPrefabToStorage(weapon, weapons, -1))
		{
			s_iSweepRefused++;
			QM_Log.Info("Test", "QM_Sweep_Weapon", "REFUSED " + weapon);
			return;
		}

		string text;
		QM_LoadoutModel model = QM_LoadoutModel.Capture(source, text);
		QM_LoadoutNode weaponNode = FindNodeByGuid(model.m_Root, weapon);
		array<QM_LoadoutNode> attachments = {};
		if (weaponNode)
			CollectAttachments(weaponNode, attachments);

		if (attachments.IsEmpty())
		{
			s_iSweepNoAttachments++;
			return;
		}

		// Expected: prefab GUID -> slot; then the saved slots are rotated (one attachment: slot 50)
		map<string, int> expected = new map<string, int>();
		array<int> slots = {};
		string types;
		foreach (QM_LoadoutNode attachment : attachments)
		{
			expected.Insert(QM_LoadoutApplier.ToGuid(attachment.m_sPrefab), attachment.m_iSlot);
			slots.Insert(attachment.m_iSlot);
			types += " " + QM_LoadoutModel.NameOf(attachment.m_sPrefab) + "=" + attachment.m_sAttach + "@" + attachment.m_iSlot;
			if (attachment.m_sAttach.IsEmpty())
				s_iSweepNoType++;
		}

		foreach (int i, QM_LoadoutNode attachment : attachments)
		{
			if (attachments.Count() == 1)
				attachment.m_iSlot = 50;
			else
				attachment.m_iSlot = slots[(i + 1) % slots.Count()];
		}

		string report;
		QM_LoadoutApplier.ApplyModel(target, model, "US", report, 0, true);
		QM_LoadoutNode after = FindNodeByGuid(QM_LoadoutModel.Capture(target, text).m_Root, weapon);
		array<QM_LoadoutNode> afterAttachments = {};
		if (after)
			CollectAttachments(after, afterAttachments);

		string wrong;
		foreach (QM_LoadoutNode attachment : afterAttachments)
		{
			string guid = QM_LoadoutApplier.ToGuid(attachment.m_sPrefab);
			int slot;
			if (!expected.Find(guid, slot))
				continue;

			if (slot != attachment.m_iSlot)
				wrong += string.Format(" %1 in %2 not %3;", QM_LoadoutModel.NameOf(attachment.m_sPrefab), attachment.m_iSlot, slot);

			expected.Remove(guid);
		}

		foreach (string missingGuid, int missingSlot : expected)
			wrong += string.Format(" {%1} missing (slot %2);", missingGuid, missingSlot);

		if (wrong.IsEmpty())
		{
			s_iSweepOk++;
			QM_Log.Info("Test", "QM_Sweep_Weapon", "OK " + weapon + " |" + types);
		}
		else
		{
			s_iSweepFailed++;
			QM_Log.Warn("Test", "QM_Sweep_Weapon", "FAILED " + weapon + " |" + types + " |" + wrong);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon attachments directly on the weapon node (not magazines: those carry no attachment type, unless the
	//! prefab has none either; both are listed by slot of a weapon storage)
	protected static void CollectAttachments(notnull QM_LoadoutNode weaponNode, notnull array<QM_LoadoutNode> outNodes)
	{
		foreach (QM_LoadoutStorage storage : weaponNode.m_aStorages)
		{
			if (!QM_LoadoutModel.IsWeaponStorage(storage.m_sClass))
				continue;

			foreach (QM_LoadoutNode child : storage.m_aNodes)
			{
				if (!child.m_sAttach.IsEmpty() || !IsMagazine(child.m_sPrefab))
					outNodes.Insert(child);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsMagazine(ResourceName prefab)
	{
		Resource resource = Resource.Load(QM_LoadoutModel.FullName(prefab));
		if (!resource || !resource.IsValid())
			return false;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		return source && SCR_BaseContainerTools.FindComponentSource(source, BaseMagazineComponent);
	}

	//------------------------------------------------------------------------------------------------
	protected static QM_LoadoutNode FindNodeByGuid(QM_LoadoutNode node, ResourceName prefab)
	{
		if (!node)
			return null;

		if (QM_LoadoutApplier.ToGuid(node.m_sPrefab) == QM_LoadoutApplier.ToGuid(prefab))
			return node;

		foreach (QM_LoadoutStorage storage : node.m_aStorages)
		{
			foreach (QM_LoadoutNode child : storage.m_aNodes)
			{
				QM_LoadoutNode found = FindNodeByGuid(child, prefab);
				if (found)
					return found;
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! First entity in the character's hierarchy (weapons and their attachments included) made from the prefab
	protected static IEntity FindEntity(notnull IEntity root, ResourceName prefab)
	{
		string guid = QM_LoadoutApplier.ToGuid(prefab);
		IEntity child = root.GetChildren();
		while (child)
		{
			if (QM_LoadoutApplier.ToGuid(SCR_ResourceNameUtils.GetPrefabName(child)) == guid)
				return child;

			IEntity deeper = FindEntity(child, prefab);
			if (deeper)
				return deeper;

			child = child.GetSibling();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static QM_LoadoutNode FindNode(QM_LoadoutNode node, string namePart)
	{
		if (!node)
			return null;

		if (FilePath.StripPath(node.m_sPrefab).Contains(namePart))
			return node;

		foreach (QM_LoadoutStorage storage : node.m_aStorages)
		{
			foreach (QM_LoadoutNode child : storage.m_aNodes)
			{
				QM_LoadoutNode found = FindNode(child, namePart);
				if (found)
					return found;
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RunApplyTimingCase()
	{
		QM_LoadoutStore store = QM_LoadoutStore.Get();
		array<QM_Loadout> loadouts = {};
		int t = System.GetTickCount();
		if (store)
			store.GetForFaction("US", 100, loadouts, true);

		int offer = System.GetTickCount() - t;
		QM_Loadout biggest;
		int biggestItems;
		foreach (QM_Loadout loadout : loadouts)
		{
			QM_LoadoutModel gear = loadout.GetGear();
			if (gear && gear.m_Root && gear.m_Root.CountItems() > biggestItems)
			{
				biggest = loadout;
				biggestItems = gear.m_Root.CountItems();
			}
		}

		if (!biggest)
		{
			QM_Log.Info("Test", "QM_SelfTest_ApplyTiming", string.Format("no US loadout in this profile (offer of %1 loadouts: %2 ms)", loadouts.Count(), offer));
			return;
		}

		IEntity character = Spawn(RIFLEMAN, Vector(1200, 2, 3280));
		if (!character)
			return;

		t = System.GetTickCount();
		string report;
		bool applied = QM_LoadoutApplier.ApplyModel(character, biggest.GetGear(), biggest.m_sFactions, report, 0, true);
		int apply = System.GetTickCount() - t;

		t = System.GetTickCount();
		string captured = QM_LoadoutApplier.Capture(character);
		int capture = System.GetTickCount() - t;

		// Second QM apply on a fresh rifleman: the prefabs are loaded now
		int again = -1;
		IEntity second = Spawn(RIFLEMAN, Vector(1203, 2, 3280));
		if (second)
		{
			t = System.GetTickCount();
			QM_LoadoutApplier.ApplyModel(second, biggest.GetGear(), biggest.m_sFactions, report, 0, true);
			again = System.GetTickCount() - t;
		}

		// The same gear with vanilla's own apply (SCR_PlayerArsenalLoadout.c:141-145, :383), captured on a rifleman
		int vanillaMs = -1;
		bool vanillaApplied;
		IEntity third = Spawn(RIFLEMAN, Vector(1206, 2, 3280));
		if (third)
		{
			JsonLoadContext context = new JsonLoadContext();
			if (context.LoadFromString(captured))
			{
				t = System.GetTickCount();
				vanillaApplied = SCR_PlayerArsenalLoadout.ApplyLoadoutString(third, context);
				vanillaMs = System.GetTickCount() - t;
			}
		}

		string text = string.Format("'%1' (%2 items): QM apply %3 ms (applied %4), again %5 ms; vanilla apply %6 ms (applied %7)", biggest.m_sName, biggestItems, apply, applied, again, vanillaMs, vanillaApplied);
		text += string.Format("; capture %1 ms, offer of %2 loadouts %3 ms", capture, loadouts.Count(), offer);
		QM_Log.Info("Test", "QM_SelfTest_ApplyTiming", text);
	}

	//------------------------------------------------------------------------------------------------
	protected static string JoinIds(notnull array<QM_Loadout> loadouts)
	{
		string text;
		foreach (QM_Loadout loadout : loadouts)
		{
			if (!text.IsEmpty())
				text += " ";

			text += loadout.m_sId;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Loadouts per locker: the settings string round trip, the faction and role filters of QM_LockerComponent on a
	//! spawned Game Master locker, and the attribute list the edit mode gets
	protected static void RunLockerSettingsCase()
	{
		string failures;
		IEntity entity = Spawn(EDITABLE_LOCKER, Vector(1190, 2, 3275));
		QM_LockerComponent locker = QM_LockerComponent.Find(entity);
		if (!locker)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "locker settings: the locker has no QM_LockerComponent");
			if (entity)
				SCR_EntityHelper.DeleteEntityAndChildren(entity);

			return;
		}

		if (locker.IsRestricted() || !locker.ServesFaction("USSR"))
			failures += " new locker is restricted;";

		QM_Loadout open = new QM_Loadout();
		QM_Loadout medic = new QM_Loadout();
		medic.m_aRoles.Insert("medic");
		QM_Loadout grenadier = new QM_Loadout();
		grenadier.m_aRoles.Insert("gl");

		if (!locker.Decode("US|medic,mg"))
			failures += " decode failed;";

		if (locker.Encode() != "US|medic,mg")
			failures += string.Format(" encode gave '%1';", locker.Encode());

		if (!locker.ServesFaction("US") || locker.ServesFaction("USSR"))
			failures += " faction filter;";

		if (!locker.OffersLoadout(medic) || locker.OffersLoadout(grenadier) || locker.OffersLoadout(open))
			failures += " role filter;";

		if (QM_LockerComponent.GetStateKey(entity) != "US|medic,mg")
			failures += " state key;";

		if (!locker.Decode(string.Empty) || locker.IsRestricted() || !locker.OffersLoadout(open))
			failures += " reset;";

		string factionKey;
		array<string> roles = {};
		if (QM_LockerComponent.ParseKey("broken", factionKey, roles))
			failures += " a key without '|' was accepted;";

		SCR_EditorAttributeList list = QM_LockerEditorAttributes.LoadList();
		int attributes;
		if (list)
			attributes = list.GetAttributesCount();

		// The two locker attributes, and the player role attribute once the config lists it
		if (attributes < 2)
			failures += string.Format(" attribute list has %1 entries;", attributes);

		SCR_EntityHelper.DeleteEntityAndChildren(entity);

		if (failures.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_LockerSettings", "faction and role filter, settings string and attribute list as expected");
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "locker settings:" + failures);
	}

	//------------------------------------------------------------------------------------------------
	//! roles.json gmOnly: a player the Game Master gave nothing cannot take the role (deploy menu check)
	protected static void RunGmOnlyRoleCase()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
		{
			QM_Log.Info("Test", "QM_SelfTest_GmOnly", "no loadout manager, case skipped");
			return;
		}

		QM_RoleSlotLoadout open = new QM_RoleSlotLoadout();
		open.QM_Apply("US", "selftest_open", "Open", ResourceName.Empty, ResourceName.Empty, 0);
		QM_RoleSlotLoadout gmOnly = new QM_RoleSlotLoadout();
		gmOnly.QM_Apply("US", "selftest_pilot", "Pilot", ResourceName.Empty, ResourceName.Empty, 0, ResourceName.Empty, true);

		string reasonOpen;
		string reasonGm;
		bool openAllowed = loadoutManager.QM_CanTakeRole(open, 0, reasonOpen);
		bool gmAllowed = loadoutManager.QM_CanTakeRole(gmOnly, 0, reasonGm);
		string result = string.Format("open role allowed: %1, gmOnly role without the GM allowed: %2 (%3)", openAllowed, gmAllowed, reasonGm);
		if (openAllowed && !gmAllowed)
			QM_Log.Info("Test", "QM_SelfTest_GmOnly", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "gmOnly role: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Which modes charge, in and outside Conflict and with supplies off; where the price comes from
	protected static void RunCostModeCase()
	{
		string failures;
		// mode, Conflict, supplies on, expected
		failures += ExpectCharging(QM_CostService.MODE_FREE, true, true, false);
		failures += ExpectCharging(QM_CostService.MODE_AUTO, true, true, true);
		failures += ExpectCharging(QM_CostService.MODE_AUTO, false, true, false);
		failures += ExpectCharging(QM_CostService.MODE_CONFLICT, true, true, true);
		failures += ExpectCharging(QM_CostService.MODE_SUPPLIES, false, true, true);
		failures += ExpectCharging(QM_CostService.MODE_SUPPLIES, false, false, false);
		failures += ExpectCharging(QM_CostService.MODE_FIXED, false, true, true);
		failures += ExpectCharging(QM_CostService.MODE_FIXED, true, false, false);

		QM_Loadout priced = new QM_Loadout();
		priced.m_iCost = 50;
		int fixedCost = QM_CostService.GetCostFor(QM_CostService.MODE_FIXED, priced, null);
		if (fixedCost != 50)
			failures += string.Format(" [fixed price: %1, expected 50]", fixedCost);

		priced.m_iCost = -5;
		fixedCost = QM_CostService.GetCostFor(QM_CostService.MODE_FIXED, priced, null);
		if (fixedCost != 0)
			failures += string.Format(" [negative fixed price: %1, expected 0]", fixedCost);

		if (QM_CostService.IsKnownMode("cheap"))
			failures += " [unknown mode 'cheap' accepted]";

		if (failures.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_CostModes", "cost modes: 8 of 8 combinations, fixed price and unknown mode as expected");
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "cost modes:" + failures);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ExpectCharging(string mode, bool isConflict, bool suppliesEnabled, bool expected)
	{
		bool charging = QM_CostService.IsChargingFor(mode, isConflict, suppliesEnabled);
		if (charging == expected)
			return string.Empty;

		return string.Format(" [%1, Conflict %2, supplies %3: charging %4, expected %5]", mode, isConflict, suppliesEnabled, charging, expected);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ExpectOffered(string label, QM_Loadout loadout, bool expected)
	{
		bool offered = QM_LockerService.IsOffered(0, "US", loadout);
		if (offered == expected)
			return string.Empty;

		return string.Format(" [%1: offered %2, expected %3]", label, offered, expected);
	}

	//------------------------------------------------------------------------------------------------
	//! Loose bipods are classified as "bipod" (needs a mod with one, RHS here); the item database counts them
	protected static void RunBipodCase()
	{
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		int bipods;
		foreach (QM_ItemInfo item : items)
		{
			if (item.m_sCategory == QM_ItemCategory.BIPOD)
				bipods++;
		}

		Resource resource = Resource.Load(RHS_HARRIS_BIPOD);
		if (!resource || !resource.IsValid())
		{
			QM_Log.Info("Test", "QM_SelfTest_Bipod", string.Format("RHS not loaded, Harris bipod not checked; bipods in the item database: %1", bipods));
			return;
		}

		string category = QM_ItemDatabase.ClassifyFromComponents(RHS_HARRIS_BIPOD);
		string result = string.Format("RHS Harris bipod classified as '%1'; bipods in the item database: %2", category, bipods);
		if (category == QM_ItemCategory.BIPOD)
			QM_Log.Info("Test", "QM_SelfTest_Bipod", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "bipod case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Locker menu preview (QM_LoadoutItems): the captured rifleman's item list has his rifle, more than one of some
	//! item (magazines) and survives encode and decode
	protected static void RunLoadoutItemsCase(string data)
	{
		string factionKey;
		QM_LoadoutModel gear = QM_LoadoutModel.FromVanilla(data, factionKey);
		string encoded = QM_LoadoutItems.Encode(gear);
		array<ResourceName> prefabs = {};
		array<int> counts = {};
		QM_LoadoutItems.Decode(encoded, prefabs, counts);

		bool rifle, several;
		int total;
		foreach (int i, ResourceName prefab : prefabs)
		{
			total += counts[i];
			if (counts[i] > 1)
				several = true;

			QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
			if (info && info.m_sCategory == QM_ItemCategory.RIFLE)
				rifle = true;
		}

		string result = string.Format("%1 distinct items, %2 in total, %3 characters; rifle: %4, an item more than once: %5", prefabs.Count(), total, encoded.Length(), rifle, several);
		if (rifle && several && prefabs.Count() > 5)
			QM_Log.Info("Test", "QM_SelfTest_LoadoutItems", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout items case: " + result);

		// Hand flares are equipment, not pistols (FlareStarParachute_M195_green.et is a Handgun to the engine)
		QM_ItemInfo flare = QM_ItemDatabase.Get().FindOrClassify("{51D9E3AEC8476BA4}Prefabs/Weapons/Flares/FlareStarParachute_M195_green.et");
		if (!flare || flare.m_sCategory != QM_ItemCategory.MISC)
			QM_Log.Error("Test", "QM_SelfTest_Failed", "hand flare is not equipment");

		// Appearance for the menu's figure: the character, clothing slots and the rifle
		string appearance = QM_LoadoutItems.EncodeAppearance(gear);
		array<string> lines = {};
		appearance.Split("\n", lines, true);
		int characters, clothes, weapons, attachments;
		foreach (string line : lines)
		{
			string kind = line.Substring(0, 1);
			if (kind == "P")
				characters++;
			else if (kind == "C")
				clothes++;
			else if (kind == "W")
				weapons++;
			else if (kind == "A")
				attachments++;
		}

		string look = string.Format("character %1, clothing %2, weapons %3, attachments %4, %5 characters", characters, clothes, weapons, attachments, appearance.Length());
		if (characters == 1 && clothes >= 4 && weapons >= 1)
			QM_Log.Info("Test", "QM_SelfTest_LoadoutAppearance", look);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout appearance case: " + look);
	}

	//------------------------------------------------------------------------------------------------
	//! Arsenal types of mods (QM_ItemDatabase.GetModTypes): a US jacket gets a type vanilla does not know. The equipment
	//! crate still lists it, the medical crate does not, both keep their own setting and their other items. With the
	//! Bundeswehr mod loaded its rank patch must be in a vanilla crate of its faction and count as clothing.
	protected static void RunModTypeCase()
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		SCR_FactionManager factions = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (!catalogs || !factions || !factions.GetFactionByKey("US"))
			return;

		ResourceName crates[2] = {"{B728C4AE0E6EB1E8}Prefabs/Props/Military/Arsenal/AmmoBoxes/USSR/AmmoBoxArsenal_Equipment_USSR.et", "{891EF8A5FB7162F1}Prefabs/Props/Military/Arsenal/AmmoBoxes/US/AmmoBoxArsenal_Medical_US.et"};
		IEntity equipmentCrate = GetGame().SpawnEntityPrefab(Resource.Load(crates[0]), GetGame().GetWorld());
		IEntity medicalCrate = GetGame().SpawnEntityPrefab(Resource.Load(crates[1]), GetGame().GetWorld());
		SCR_ArsenalComponent equipment = SCR_ArsenalComponent.FindArsenalComponent(equipmentCrate);
		SCR_ArsenalComponent medical = SCR_ArsenalComponent.FindArsenalComponent(medicalCrate);

		array<SCR_ArsenalItem> jackets = {};
		catalogs.GetFactionArsenalItems(jackets, SCR_Faction.Cast(factions.GetFactionByKey("US")), SCR_EArsenalItemType.TORSO);
		SCR_FactionAffiliationComponent affiliation;
		if (equipmentCrate)
			affiliation = SCR_FactionAffiliationComponent.Cast(equipmentCrate.FindComponent(SCR_FactionAffiliationComponent));

		string result = string.Format("equipment crate %1, its faction component %2, medical crate %3, US jackets %4", equipment, affiliation, medical, jackets.Count());
		bool ok;
		if (equipment && medical && affiliation && !jackets.IsEmpty())
		{
			// The USSR crate set to US: in the Fsch mod set the US equipment crate has no faction component
			affiliation.SetAffiliatedFaction(factions.GetFactionByKey("US"));
			SCR_ArsenalItem jacket = jackets[0];
			ResourceName prefab = jacket.GetItemResourceName();
			array<ResourceName> before = {};
			array<ResourceName> inEquipment = {};
			array<ResourceName> inMedical = {};
			equipment.GetAvailablePrefabs(before);
			int types = equipment.GetSupportedArsenalItemTypes();
			int ownType = jacket.QM_SetTypeForTest(1 << 28);
			int modTypes = QM_ItemDatabase.QM_SetModTypeForTest(prefab, 1 << 28);
			equipment.GetAvailablePrefabs(inEquipment);
			medical.GetAvailablePrefabs(inMedical);
			jacket.QM_SetTypeForTest(ownType);
			QM_ItemDatabase.QM_SetModTypeForTest(prefab, 0, modTypes);

			bool listed = inEquipment.Contains(prefab);
			bool absent = !inMedical.Contains(prefab) && !inMedical.IsEmpty();
			bool same = inEquipment.Count() == before.Count() && types == equipment.GetSupportedArsenalItemTypes();
			ok = listed && absent && same;
			result = string.Format("%1 with a mod's type: in the equipment crate %2, not in the medical crate %3, crate otherwise unchanged %4 (%5 items, %6 medical)", FilePath.StripPath(prefab), listed, absent, same, inEquipment.Count(), inMedical.Count());

			SCR_Faction bundeswehr = SCR_Faction.Cast(factions.GetFactionByKey("BWAR"));
			ResourceName patch = "{BAEDD938248FDBB9}Prefabs/Items/Equipment/Patches/NATO/BWAR_Patch_NATO_0.et";
			if (bundeswehr && catalogs.GetEntryWithPrefabFromFactionCatalog(EEntityCatalogType.ITEM, patch, bundeswehr))
			{
				affiliation.SetAffiliatedFaction(bundeswehr);
				array<ResourceName> offered = {};
				equipment.GetAvailablePrefabs(offered);
				int patches;
				foreach (ResourceName item : offered)
				{
					if (item.Contains("/Patches/"))
						patches++;
				}

				string group = QM_ArsenalFilter.GroupOf(patch);
				ok = ok && offered.Contains(patch) && group == QM_ArsenalFilter.CLOTHING;
				result += string.Format("; Bundeswehr: %1 patches in the vanilla crate, group %2", patches, group);
			}
		}

		SCR_EntityHelper.DeleteEntityAndChildren(equipmentCrate);
		SCR_EntityHelper.DeleteEntityAndChildren(medicalCrate);
		if (ok)
			QM_Log.Info("Test", "QM_SelfTest_ModTypes", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "mod arsenal types: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Text search in crates (QM_ArsenalFilter): the M16A2's display name is read from its prefab, "m16" keeps it and
	//! drops the AK-74, an empty search keeps both. The filter state is reset afterwards.
	protected static void RunArsenalSearchCase()
	{
		QM_ArsenalFilter.Reset();
		string m16Name = QM_ArsenalFilter.NameOf(US_M16);
		string akName = QM_ArsenalFilter.NameOf(USSR_AK74);
		QM_ArsenalFilter.SetSearch(" M16 ");
		bool m16Kept = QM_ArsenalFilter.Matches(US_M16);
		bool akDropped = !QM_ArsenalFilter.Matches(USSR_AK74);
		QM_ArsenalFilter.SetSearch("");
		bool bothWithout = QM_ArsenalFilter.Matches(US_M16) && QM_ArsenalFilter.Matches(USSR_AK74);
		QM_ArsenalFilter.Reset();

		// The numbers in the category bar
		QM_ArsenalFilter.NoteListed(US_M16);
		QM_ArsenalFilter.NoteListed(USSR_AK74);
		bool counted = QM_ArsenalFilter.Count(QM_ArsenalFilter.ALL) == 2 && QM_ArsenalFilter.Count(QM_ItemCategory.RIFLE) == 2 && QM_ArsenalFilter.Count(QM_ItemCategory.MG) == 0;
		QM_ArsenalFilter.Reset();

		string result = string.Format("names '%1' and '%2'; search m16 keeps the M16: %3, drops the AK-74: %4; empty search keeps both: %5; counts %6", m16Name, akName, m16Kept, akDropped, bothWithout, counted);
		if (m16Kept && akDropped && bothWithout && counted && !m16Name.Contains("rifle_m16"))
			QM_Log.Info("Test", "QM_SelfTest_ArsenalSearch", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "arsenal search case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! The spawn sweep's selection on a vanilla grenadier: a profile without rifles and with "max" 3 for his
	//! magazine selects the rifle and the loose magazines over 3 (the loaded one counts and stays), nothing else
	protected static void RunSpawnSweepCase()
	{
		IEntity character = Spawn(CAMPAIGN_GRENADIER, Vector(1185, 2, 3285));
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "spawn sweep case: could not spawn " + CAMPAIGN_GRENADIER);
			return;
		}

		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = "selftest_norifle";
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = "all_but_rifles";
		foreach (string category : {QM_ItemCategory.MG, QM_ItemCategory.PISTOL, QM_ItemCategory.LAUNCHER, QM_ItemCategory.SNIPER, QM_ItemCategory.AMMO,
			QM_ItemCategory.GRENADE, QM_ItemCategory.EXPLOSIVE, QM_ItemCategory.OPTIC, QM_ItemCategory.BIPOD, QM_ItemCategory.ATTACHMENT, QM_ItemCategory.UNIFORM,
			QM_ItemCategory.VEST, QM_ItemCategory.HELMET, QM_ItemCategory.BACKPACK, QM_ItemCategory.RADIO, QM_ItemCategory.MEDICAL, QM_ItemCategory.TOOL, QM_ItemCategory.MISC})
		{
			group.m_aCategories.Insert(category);
		}

		profile.m_aGroups.Insert(group);
		QM_RuleContext context = new QM_RuleContext();
		context.m_bUnclassifiedAllow = true;

		// The rifle and its loaded magazine
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> listed = {};
		manager.GetItems(listed);
		IEntity rifle;
		ResourceName magazinePrefab;
		foreach (IEntity item : listed)
		{
			BaseWeaponComponent weapon;
			if (item)
				weapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));

			if (!rifle && weapon && weapon.GetCurrentMagazine() && QM_ItemDatabase.Get().FindOrClassify(QM_InventoryGuard.PrefabOf(item)).m_sCategory == QM_ItemCategory.RIFLE)
			{
				rifle = item;
				magazinePrefab = QM_InventoryGuard.PrefabOf(weapon.GetCurrentMagazine().GetOwner());
			}
		}

		int carried = QM_RuleEngine.CountCarried(character, magazinePrefab);
		group.m_mMax.Set(QM_LoadoutApplier.ToGuid(magazinePrefab), 3);

		array<IEntity> selected = {};
		array<string> reasons = {};
		array<int> maxima = {};
		int checkedItems = QM_InventoryGuard.SelectForRemoval(character, profile, context, "US", selected, reasons, maxima);

		int magazines;
		int others;
		foreach (IEntity item : selected)
		{
			if (QM_InventoryGuard.PrefabOf(item) == magazinePrefab)
				magazines++;
			else if (item != rifle)
				others++;
		}

		bool passed = rifle && selected.Contains(rifle) && magazines == carried - 3 && others == 0;
		string result = string.Format("%1 items checked; rifle %2 selected: %3; magazines carried %4 (max 3), surplus selected %5; other items selected %6",
			checkedItems, FilePath.StripPath(QM_InventoryGuard.PrefabOf(rifle)), selected.Contains(rifle), carried, magazines, others);
		if (passed)
			QM_Log.Info("Test", "QM_SelfTest_SpawnSweep", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "spawn sweep case: " + result);

		SCR_EntityHelper.DeleteEntityAndChildren(character);
	}

	//------------------------------------------------------------------------------------------------
	//! Settings page IFAK (Ben, 18 December 2026): the button list holds the medical items and no rifle; saline joins
	//! the IFAK, the rules then release it for medical_ifak; it leaves again. The file is read again afterwards.
	protected static void RunIfakTargetCase()
	{
		QM_ArsenalBrowser browser = QM_ArsenalBrowser.Get();
		array<ResourceName> medical = {};
		QM_ArsenalBrowser.GetMedicalItems(medical);
		bool listed = medical.Contains(SALINE) && !medical.Contains(US_M16);
		set<string> withSaline = new set<string>();
		foreach (string before : browser.IfakOf())
			withSaline.Insert(before);

		withSaline.Insert(QM_LoadoutApplier.ToGuid(SALINE));
		browser.SetIfak_S(withSaline, 0);
		bool released = Allows(ProfileWith(QM_ItemCategory.MEDICAL_IFAK), QM_RuleStore.Get().GetContext(), SALINE);
		set<string> without = new set<string>();
		foreach (string guid : withSaline)
			without.Insert(guid);

		without.RemoveItem(QM_LoadoutApplier.ToGuid(SALINE));
		browser.SetIfak_S(without, 0);
		bool removed = !Allows(ProfileWith(QM_ItemCategory.MEDICAL_IFAK), QM_RuleStore.Get().GetContext(), SALINE);
		// The test must not save arsenal.json
		browser.CancelCommit();
		QM_ArsenalBrowser.ReloadFile();
		QM_RuleStore.ReloadFile();
		bool ok = listed && released && removed;
		string result = string.Format("%1 medical items, saline listed and rifle not %2, released for medical_ifak %3, removed again %4", medical.Count(), listed, released, removed);
		if (ok)
			QM_Log.Info("Test", "QM_SelfTest_IfakTarget", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "IFAK case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Hidden built-in parts (QM_ItemDatabase.IsHiddenPart): a STANAG magazine is not hidden; with GRS loaded (Fsch modset)
	//! the storage of its backpacks is, its level 4 plate is not
	protected static void RunHiddenPartsCase()
	{
		QM_ItemDatabase database = QM_ItemDatabase.Get();
		QM_ItemInfo stanag = database.FindOrClassify(US_STANAG);
		bool stanagHidden = true;
		if (stanag)
			stanagHidden = QM_ItemDatabase.IsHiddenPart(stanag);

		bool stanagOk = !stanagHidden;
		string result = string.Format("STANAG hidden %1", stanagHidden);

		bool grs = true;
		QM_ItemInfo storage = database.FindOrClassify("{1E85BB5661014294}Prefabs/Item/GRS_BackpackStorage.et");
		QM_ItemInfo plate = database.FindOrClassify("{CCBF0FD1B25F473A}Prefabs/Equipment/Armor_Plates/Front/GRS_Front_Plate_Level_4.et");
		if (storage && plate)
		{
			bool storageHidden = QM_ItemDatabase.IsHiddenPart(storage);
			bool plateHidden = QM_ItemDatabase.IsHiddenPart(plate);
			grs = storageHidden && !plateHidden;
			result += string.Format(", GRS backpack storage hidden %1, level 4 plate hidden %2", storageHidden, plateHidden);
		}
		else
		{
			result += ", GRS not loaded";
		}

		if (stanagOk && grs)
			QM_Log.Info("Test", "QM_SelfTest_HiddenParts", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "hidden parts: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! The parts an ALICE vest brings in its loadout slots (magazine pouches, canteen holders, buttpack, first aid
	//! pouch, bayonet scabbard) are in no arsenal catalog. A player without a profile and "unclassified": "deny" must
	//! keep them: the spawn sweep selects none of them (seen on the group server on 9 December 2026).
	protected static void RunBuiltInPartsCase()
	{
		IEntity character = Spawn(RIFLEMAN, Vector(1190, 2, 3285));
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "built-in parts case: could not spawn " + RIFLEMAN);
			return;
		}

		QM_RuleContext context = new QM_RuleContext();
		context.m_bUnclassifiedAllow = false;

		array<IEntity> selected = {};
		array<string> reasons = {};
		array<int> maxima = {};
		int checkedItems = QM_InventoryGuard.SelectForRemoval(character, null, context, "US", selected, reasons, maxima);

		string names;
		foreach (int i, IEntity item : selected)
		{
			InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			string storage = "none";
			if (itemComponent && itemComponent.GetParentSlot() && itemComponent.GetParentSlot().GetStorage())
				storage = itemComponent.GetParentSlot().GetStorage().ClassName();

			names += string.Format(" %1 (parent is character: %2, storage %3, %4)", FilePath.StripPath(QM_InventoryGuard.PrefabOf(item)), item.GetParent() == character, storage, reasons[i]);
		}

		string result = string.Format("%1 items checked, %2 selected:%3", checkedItems, selected.Count(), names);
		if (selected.IsEmpty() && checkedItems > 0)
			QM_Log.Info("Test", "QM_SelfTest_BuiltInParts", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "built-in parts case: " + result);

		SCR_EntityHelper.DeleteEntityAndChildren(character);
	}

	//------------------------------------------------------------------------------------------------
	//! "allow" and "deny" match parent prefabs: an allow of the bandage's parent releases the bandage but not the
	//! tourniquet; a deny of that parent refuses the bandage in a profile that allows medical items
	protected static void RunInheritedAllowCase()
	{
		array<string> lineage = QM_ItemDatabase.Get().LineageOf(BANDAGE);
		if (lineage.Count() < 2)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("inherited allow case: %1 has no parent prefab (%2)", FilePath.StripPath(BANDAGE), lineage.Count()));
			return;
		}

		string parent = lineage[1];
		QM_RuleContext context = new QM_RuleContext();
		context.m_bUnclassifiedAllow = false;

		QM_RuleProfile allowParent = new QM_RuleProfile();
		allowParent.m_sId = "selftest_allow_parent";
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = "everyone";
		group.m_Allow.Insert(parent);
		allowParent.m_aGroups.Insert(group);

		QM_RuleProfile denyParent = ProfileWith(QM_ItemCategory.MEDICAL);
		denyParent.m_Deny.Insert(parent);

		bool bandageAllowed = Allows(allowParent, context, BANDAGE);
		bool tourniquetAllowed = Allows(allowParent, context, TOURNIQUET);
		bool bandageDenied = !Allows(denyParent, context, BANDAGE);
		bool tourniquetKept = Allows(denyParent, context, TOURNIQUET);

		// Nearest rule wins (stage 2, 11 December 2026; GRS_Stranddhogg_Base denied, GRS_Stranddhogg_Coyote allowed)
		string child = lineage[0];
		QM_RuleProfile denyParentAllowChild = ProfileWith(QM_ItemCategory.MEDICAL);
		denyParentAllowChild.m_Deny.Insert(parent);
		QM_RuleGroup childGroup = new QM_RuleGroup();
		childGroup.m_sName = "arsenalBrowser";
		childGroup.m_Allow.Insert(child);
		denyParentAllowChild.m_aGroups.Insert(childGroup);

		QM_RuleProfile allowParentDenyChild = new QM_RuleProfile();
		allowParentDenyChild.m_sId = "selftest_allow_parent_deny_child";
		allowParentDenyChild.m_aGroups.Insert(group);
		allowParentDenyChild.m_Deny.Insert(child);

		QM_RuleContext offParentOnChild = new QM_RuleContext();
		offParentOnChild.m_NoProfileDeny.Insert(parent);
		offParentOnChild.m_NoProfileAllow.Insert(child);
		QM_RuleContext onParentOffChild = new QM_RuleContext();
		onParentOffChild.m_NoProfileAllow.Insert(parent);
		onParentOffChild.m_NoProfileDeny.Insert(child);

		bool childOverParent = Allows(denyParentAllowChild, context, BANDAGE);
		bool childDenyOverParent = !Allows(allowParentDenyChild, context, BANDAGE);
		bool noProfileChildOn = Allows(null, offParentOnChild, BANDAGE);
		bool noProfileChildOff = !Allows(null, onParentOffChild, BANDAGE);
		bool nearest = childOverParent && childDenyOverParent && noProfileChildOn && noProfileChildOff;

		string result = string.Format("lineage of %1: %2 prefabs; allow of parent %3: bandage %4, tourniquet %5; deny of parent: bandage refused %6, tourniquet allowed %7",
			FilePath.StripPath(BANDAGE), lineage.Count(), parent, bandageAllowed, tourniquetAllowed, bandageDenied, tourniquetKept);
		result += "; nearest rule: child allow over parent deny " + childOverParent.ToString() + ", child deny over parent allow " + childDenyOverParent.ToString()
			+ ", without profile child on " + noProfileChildOn.ToString() + ", child off " + noProfileChildOff.ToString();
		if (bandageAllowed && !tourniquetAllowed && bandageDenied && tourniquetKept && nearest)
			QM_Log.Info("Test", "QM_SelfTest_InheritedAllow", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "inherited allow case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Long texts over the engine limits (Substring 8191, Format about 8000; 10 December 2026, group server):
	//! QM_Str pieces, a rule profile of about 50,000 characters, and a loadout padded to over 20,000 characters
	//! that must still be remapped, read and applied
	protected static void RunLongStringCase()
	{
		string chunk = "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF";
		string longText;
		for (int i = 0; i < 250; i++)
			longText += chunk;

		longText += "END";
		string sliced = QM_Str.Slice(longText, 0, longText.Length());
		string tail = QM_Str.Tail(longText, 5);
		bool sliceOk = sliced == longText && tail.Length() == longText.Length() - 5 && tail.EndsWith("END");

		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = "selftest_long";
		string lastGuid;
		for (int g = 0; g < 3000; g++)
		{
			lastGuid = "QMTEST" + g.ToString(10);
			profile.m_Deny.Insert(lastGuid);
		}

		string encoded = profile.Encode();
		QM_RuleProfile decoded = QM_RuleProfile.Decode(encoded);
		bool rulesOk = decoded && decoded.m_Deny.Count() == profile.m_Deny.Count() && decoded.m_Deny.Contains(lastGuid);
		int decodedCount = -1;
		if (decoded)
			decodedCount = decoded.m_Deny.Count();

		bool loadoutOk;
		int paddedLength;
		string report;
		IEntity source = Spawn(RIFLEMAN, Vector(1175, 2, 3300));
		IEntity target = Spawn(MACHINE_GUNNER, Vector(1178, 2, 3300));
		if (source && target)
		{
			string data = QM_LoadoutApplier.Capture(source);
			int open = data.IndexOf("{");
			if (open >= 0)
			{
				// An extra key the reader ignores, so the real content sits behind the 8191st character
				string padded = QM_Str.Slice(data, 0, open + 1) + "\"qmPad\":\"" + longText + "\"," + QM_Str.Tail(data, open + 1);
				paddedLength = padded.Length();
				string factionKey;
				QM_LoadoutModel model = QM_LoadoutModel.FromVanilla(padded, factionKey);
				bool readable = model && !model.IsEmpty() && factionKey == "US";
				bool applied = QM_LoadoutApplier.Apply(target, padded, report);
				loadoutOk = readable && applied;
			}
		}

		string result = string.Format("pieces %1 (%2 characters); rule profile %3 (%4 characters, %5 entries, %9 decoded); loadout %6 (%7 characters: %8)",
			sliceOk, longText.Length(), rulesOk, encoded.Length(), profile.m_Deny.Count(), loadoutOk, paddedLength, report, decodedCount);
		if (sliceOk && rulesOk && loadoutOk)
			QM_Log.Info("Test", "QM_SelfTest_LongStrings", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "long strings case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! roles.enabled off: no role slots for any faction, no rule profile, every loadout offered; on again restores
	protected static void RunRolesOffCase()
	{
		QM_Config config = QM_Config.Get();
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!loadoutManager || !us)
		{
			QM_Log.Info("Test", "QM_SelfTest_RolesOff", "no loadout manager or no US faction, not checked");
			return;
		}

		bool rolesBefore = loadoutManager.QM_HasRolesForFaction(us);
		config.SetSettingBool("roles.enabled", false);
		QM_RoleService.PublishRoles();
		bool rolesOff = !loadoutManager.QM_HasRolesForFaction(us);
		bool noProfile = QM_RuleEngine.ProfileOf(0, "US") == null;
		QM_Loadout forMedic = new QM_Loadout();
		forMedic.m_aRoles.Insert("medic");
		bool offered = QM_LockerService.IsOffered(0, "US", forMedic);

		// Items no arsenal lists (BON's animation items) pass without a profile while roles are off, unless
		// whitelist.json names "unclassified" itself
		ResourceName uncatalogued = "{42232FFE6E7AC415}Prefabs/Items/Core/Item_Base.et";
		QM_RuleStore.Get().ResetContext();
		bool helperOff = Allows(null, QM_RuleStore.Get().GetContext(), uncatalogued) || QM_RuleStore.Get().AllowsUnclassified();

		config.SetSettingBool("roles.enabled", true);
		QM_RoleService.PublishRoles();
		QM_RuleStore.Get().ResetContext();
		bool helperOn = Allows(null, QM_RuleStore.Get().GetContext(), uncatalogued) == QM_RuleStore.Get().AllowsUnclassified();
		bool rolesBack = loadoutManager.QM_HasRolesForFaction(us) == rolesBefore;

		string result = string.Format("roles before %1; off: no slots %2, no profile %3, medic loadout offered %4, uncatalogued item allowed %5; on again restored %6, uncatalogued follows unclassified %7", rolesBefore, rolesOff, noProfile, offered, helperOff, rolesBack, helperOn);
		if (rolesOff && noProfile && offered && helperOff && rolesBack && helperOn)
			QM_Log.Info("Test", "QM_SelfTest_RolesOff", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "roles off case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! BON Action Animations, only with the mod loaded: its animation item base passes a profile that does not
	//! allow it while arsenal.compatBonItems is on, and follows the rules again when it is off
	protected static void RunBonItemsCase()
	{
		ResourceName bonBase = "{" + QM_RuleEngine.BON_ANIMATION_ITEM_BASE + "}Prefabs/AnimatorItems/AnimationPlayerItem_Base.et";
		if (!Resource.Load(bonBase).IsValid())
		{
			QM_Log.Info("Test", "QM_SelfTest_BonItems", "BON Action Animations is not loaded, not checked");
			return;
		}

		QM_RuleProfile profile = ProfileWith(QM_ItemCategory.AMMO);
		QM_RuleContext context = new QM_RuleContext();
		bool on = Allows(profile, context, bonBase);
		context.m_bBonItemsAllow = false;
		bool off = Allows(profile, context, bonBase);
		string result = string.Format("allowed with the setting on %1, refused with it off %2", on, !off);
		if (on && !off)
			QM_Log.Info("Test", "QM_SelfTest_BonItems", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "BON items case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Repair: an item no loaded mod provides goes out with its content, loaded items stay
	protected static void RunRepairCase()
	{
		QM_LoadoutModel model = new QM_LoadoutModel();
		model.m_Root.m_sPrefab = US_M16;
		QM_LoadoutStorage storage = new QM_LoadoutStorage();
		model.m_Root.m_aStorages.Insert(storage);
		QM_LoadoutNode kept = new QM_LoadoutNode();
		kept.m_sPrefab = US_M67;
		storage.m_aNodes.Insert(kept);
		QM_LoadoutNode missing = new QM_LoadoutNode();
		missing.m_sPrefab = "{0000000000000BAD}Prefabs/QM_SelfTest/Missing.et";
		QM_LoadoutStorage inner = new QM_LoadoutStorage();
		missing.m_aStorages.Insert(inner);
		QM_LoadoutNode content = new QM_LoadoutNode();
		content.m_sPrefab = CANTEEN;
		inner.m_aNodes.Insert(content);
		storage.m_aNodes.Insert(missing);
		// Preview first (Ben, 18 December 2026): counts the same, changes nothing; names of items no longer held, and
		// "data" next to readable gear, are tidied up
		QM_Loadout loadout = new QM_Loadout();
		loadout.m_Gear = model;
		loadout.m_sData = "old vanilla text";
		loadout.m_aItemNames = {"0000000000000BAD=Missing", "00000000000000AA=Gone", QM_LoadoutApplier.ToGuid(US_M67) + "=Grenade"};
		int previewed, previewNames;
		string list, full;
		bool previewChanges = loadout.Repair(false, previewed, previewNames, list, full);
		bool previewOk = previewChanges && previewed == 2 && previewNames == 2 && storage.m_aNodes.Count() == 2 && loadout.m_aItemNames.Count() == 3 && !loadout.m_sData.IsEmpty() && list == "Missing";
		int removed, staleNames;
		loadout.Repair(true, removed, staleNames, list, full);
		bool ok = previewOk && removed == 2 && staleNames == 2 && storage.m_aNodes.Count() == 1 && storage.m_aNodes[0] == kept && loadout.m_aItemNames.Count() == 1 && loadout.m_sData.IsEmpty();
		string result = string.Format("took out %1 items (expected 2: the missing item and its content), kept the grenade, preview changed nothing %2, %3 names and the data field dropped: %4", removed, previewOk, staleNames, ok);
		if (ok)
			QM_Log.Info("Test", "QM_SelfTest_Repair", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "repair case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! QM_ItemDatabase.ReadWeaponType reads the type from the prefab source; it must match EWeaponType for four
	//! vanilla weapons (review 18 December 2026, the last TODO(verify-api))
	protected static void RunWeaponTypeCase()
	{
		array<ResourceName> prefabs = {US_M16, "{D2B48DEBEF38D7D7}Prefabs/Weapons/MachineGuns/M249/MG_M249.et",
			"{9C5C20FB0E01E64F}Prefabs/Weapons/Launchers/M72/Launcher_M72A3.et", "{1353C6EAD1DCFE43}Prefabs/Weapons/Handguns/M9/Handgun_M9.et"};
		array<int> expected = {EWeaponType.WT_RIFLE, EWeaponType.WT_MACHINEGUN, EWeaponType.WT_ROCKETLAUNCHER, EWeaponType.WT_HANDGUN};
		string result;
		bool ok = true;
		foreach (int i, ResourceName prefab : prefabs)
		{
			int read = -1;
			Resource resource = Resource.Load(prefab);
			IEntitySource source;
			if (resource && resource.IsValid())
				source = SCR_BaseContainerTools.FindEntitySource(resource);

			IEntityComponentSource weapon;
			if (source)
				weapon = SCR_BaseContainerTools.FindComponentSource(source, BaseWeaponComponent);

			if (weapon)
				read = QM_ItemDatabase.ReadWeaponType(weapon);

			ok = ok && read == expected[i];
			result += string.Format(" %1=%2/%3", FilePath.StripExtension(FilePath.StripPath(prefab)), read, expected[i]);
		}

		if (ok)
			QM_Log.Info("Test", "QM_SelfTest_WeaponTypes", "read/expected:" + result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "weapon type case, read/expected:" + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Long network messages (QM_Message, review 18 December 2026): a field longer than Substring and Format can
	//! handle, empty fields and fields with ":" and digits survive Pack and Unpack; parts arriving backwards and two
	//! messages crossing are put together; a message with too many parts is refused
	protected static void RunMessageCase()
	{
		string longField;
		for (int i = 0; i < 3000; i++)
			longField += "0123456789";

		array<string> fields = {"12:34", string.Empty, longField, "end"};
		string packed = QM_Message.Pack(fields);
		array<string> unpacked = {};
		bool packOk = QM_Message.Unpack(packed, unpacked) && unpacked.Count() == 4 && unpacked[0] == "12:34" && unpacked[1].IsEmpty() && unpacked[2] == longField && unpacked[3] == "end";

		array<string> parts = {};
		QM_Message.Cut(packed, parts);
		array<string> otherParts = {};
		array<string> otherFields = {"short"};
		QM_Message.Cut(QM_Message.Pack(otherFields), otherParts);
		QM_MessageAssembler assembler = new QM_MessageAssembler();
		string whole, other;
		bool early;
		for (int p = parts.Count() - 1; p >= 0; p--)
		{
			if (assembler.Add(QM_Message.ARSENAL, 7, p, parts.Count(), parts[p], whole) && p > 0)
				early = true;

			if (p == parts.Count() / 2)
				assembler.Add(QM_Message.ROLES, 8, 0, otherParts.Count(), otherParts[0], other);
		}

		bool assembleOk = !early && whole == packed && other == QM_Message.Pack(otherFields) && parts.Count() > 10;
		string ignored;
		bool refused = !assembler.Add(QM_Message.ROLES, 9, 0, QM_Message.MAX_PARTS + 1, "x", ignored);

		string result = string.Format("pack %1, assemble %2 (%3 parts), too many parts refused %4", packOk, assembleOk, parts.Count(), refused);
		if (packOk && assembleOk && refused)
			QM_Log.Info("Test", "QM_SelfTest_Messages", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "message case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! "faction" of a loadout: one key, a comma list or "*"; the apply check uses the taker's faction if it is listed
	protected static void RunLoadoutFactionsCase()
	{
		QM_Loadout single = new QM_Loadout();
		single.m_sFactions = "BWAR";
		QM_Loadout list = new QM_Loadout();
		list.m_sFactions = "BWAR, US";
		QM_Loadout all = new QM_Loadout();
		all.m_sFactions = "*";
		bool singleOk = single.IsForFaction("BWAR") && !single.IsForFaction("US") && single.FactionFor("US") == "BWAR";
		bool listOk = list.IsForFaction("US") && list.IsForFaction("BWAR") && !list.IsForFaction("USSR") && !list.IsForFaction("") && list.FactionFor("US") == "US" && list.FactionFor("USSR") == "BWAR, US";
		bool allOk = all.IsForFaction("USSR") && all.FactionFor("USSR") == "USSR";
		// Capture dialog choice (Ben, 18 December 2026): unknown keys are dropped, the own faction stays first
		bool choiceOk = QM_LockerService.FactionsFor("US", "US, USSR") == "US, USSR" && QM_LockerService.FactionsFor("US", "US, NOPE") == "US"
			&& QM_LockerService.FactionsFor("US", "*") == "*" && QM_LockerService.FactionsFor("US", "") == "US";
		array<string> roles = {};
		QM_LockerService.RolesFor("own", "*", roles);
		bool rolesAll = roles.IsEmpty();
		QM_LockerService.RolesFor("own", "", roles);
		bool rolesOwn = roles.Count() == 1 && roles[0] == "own";
		QM_LockerService.RolesFor("own", "no_such_role, also_none", roles);
		choiceOk = choiceOk && rolesAll && rolesOwn && roles.Count() == 1 && roles[0] == "own";
		string result = string.Format("single %1, list %2, all %3, capture choice %4", singleOk, listOk, allOk, choiceOk);
		if (singleOk && listOk && allOk && choiceOk)
			QM_Log.Info("Test", "QM_SelfTest_LoadoutFactions", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout factions case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! The server's check of a typed loadout name: trimmed, separators replaced, cut to NAME_MAX, blank refused
	protected static void RunCaptureNameCase()
	{
		bool trimmed = QM_LockerService.CleanName("  Grenadier  ") == "Grenadier";
		bool separators = QM_LockerService.CleanName("A|B\nC") == "A B C";
		bool cut = QM_LockerService.CleanName("0123456789012345678901234567890123456789").Length() == QM_LockerService.NAME_MAX;
		bool blank = QM_LockerService.CleanName(" \t ").IsEmpty();
		string result = string.Format("trimmed %1, separators replaced %2, cut to %3: %4, blank refused %5", trimmed, separators, QM_LockerService.NAME_MAX, cut, blank);
		if (trimmed && separators && cut && blank)
			QM_Log.Info("Test", "QM_SelfTest_CaptureName", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "capture name case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool Allows(QM_RuleProfile profile, QM_RuleContext context, ResourceName prefab)
	{
		string reason;
		return QM_RuleEngine.Evaluate(profile, context, prefab, reason);
	}

	//------------------------------------------------------------------------------------------------
	//! A test profile with one group that releases one category
	protected static QM_RuleProfile ProfileWith(string category)
	{
		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = "selftest_" + category;
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = "equipment";
		group.m_aCategories.Insert(category);
		profile.m_aGroups.Insert(group);
		return profile;
	}

	//------------------------------------------------------------------------------------------------
	//! The deploy menu list of the US faction holds only QM role slots, also through the group variant
	protected static void RunRoleCase()
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		array<ref SCR_BasePlayerLoadout> loadouts = {};
		loadoutManager.GetPlayerLoadoutsByFaction(us, loadouts);

		string names;
		int vanillaCount;
		foreach (SCR_BasePlayerLoadout loadout : loadouts)
		{
			QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(loadout);
			if (!slot)
			{
				vanillaCount++;
				continue;
			}

			names += string.Format(" %1=%2[%3]", loadoutManager.GetLoadoutIndex(slot), slot.QM_GetRoleId(), FilePath.StripPath(slot.GetLoadoutResource()));
		}

		QM_Log.Info("Test", "QM_SelfTest_Roles", string.Format("US deploy list: %1 entries, %2 vanilla (expected 0), total pool %3:%4", loadouts.Count(), vanillaCount, loadoutManager.GetLoadoutCount(), names));
	}

	//------------------------------------------------------------------------------------------------
	//! Automatic base kit on the medic's spawn prefab: only clothing and gadgets remain, labels follow the role
	protected static void RunBaseKitCase()
	{
		QM_Role medic = QM_RoleStore.Get().Find("medic");
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!medic || !us)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit case: no medic role or no US faction");
			return;
		}

		ResourceName prefab = QM_RoleService.ResolvePrefab(medic, us, GetGame().GetLoadoutManager());
		IEntity character = Spawn(prefab, Vector(1175, 2, 3285));
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit case: could not spawn " + prefab);
			return;
		}

		int before = CountItems(character);
		string report;
		bool applied = QM_BaseKit.Apply(character, medic, 0, report);
		QM_BaseKit.SetRoleLabels(character, medic);

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		string names;
		foreach (IEntity item : listed)
		{
			if (items.Insert(item))
				names += " " + FilePath.StripExtension(FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(item)));
		}

		array<EEditableEntityLabel> labels = {};
		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(character.FindComponent(SCR_EditableCharacterComponent));
		if (editable)
			editable.GetCustomCharacterLabels(labels);

		string labelNames;
		foreach (EEditableEntityLabel label : labels)
		{
			labelNames += " " + typename.EnumToString(EEditableEntityLabel, label);
		}

		QM_Log.Info("Test", "QM_SelfTest_BaseKit", string.Format("%1: applied=%2, %3 -> %4 items (%5); left:%6; labels:%7", FilePath.StripPath(prefab), applied, before, items.Count(), report, names, labelNames));
	}

	//------------------------------------------------------------------------------------------------
	//! Map, compass and radio follow kits.* alone (Ben, 11 December 2026): a map and a compass in baseKitItems (the Fsch
	//! roles.json) give exactly one of each, and map off leaves no map although baseKitItems lists one
	protected static void RunKitTogglesCase()
	{
		QM_Role medic = QM_RoleStore.Get().Find("medic");
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!medic || !us)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "kit toggles case: no medic role or no US faction");
			return;
		}

		QM_Config config = QM_Config.Get();
		int flagsBefore = config.GetKitItemFlags();
		array<ref QM_BaseKitItem> saved = medic.m_aBaseKitItems;
		medic.m_aBaseKitItems = {};
		foreach (ResourceName gadget : {MAP_US, COMPASS_SY183})
		{
			QM_BaseKitItem item = new QM_BaseKitItem();
			item.m_sPrefab = gadget;
			medic.m_aBaseKitItems.Insert(item);
		}

		ResourceName prefab = QM_RoleService.ResolvePrefab(medic, us, GetGame().GetLoadoutManager());
		IEntity allOn = Spawn(prefab, Vector(1178, 2, 3290));
		IEntity mapOff = Spawn(prefab, Vector(1181, 2, 3290));
		string reportOn, reportOff;
		if (allOn && mapOff)
		{
			config.SetKitItemFlags(QM_BaseKit.KIT_ALL);
			QM_BaseKit.Apply(allOn, medic, 0, reportOn);
			config.SetKitItemFlags(QM_Config.KIT_COMPASS | QM_Config.KIT_RADIO);
			QM_BaseKit.Apply(mapOff, medic, 0, reportOff);
		}

		config.SetKitItemFlags(flagsBefore);
		medic.m_aBaseKitItems = saved;
		if (!allOn || !mapOff)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "kit toggles case: could not spawn " + prefab);
			return;
		}

		int mapsOn = CountWith(allOn, SCR_MapGadgetComponent);
		int compassesOn = CountWith(allOn, SCR_CompassComponent);
		int mapsOff = CountWith(mapOff, SCR_MapGadgetComponent);
		int compassesOff = CountWith(mapOff, SCR_CompassComponent);
		string result = "all on: maps " + mapsOn.ToString() + ", compasses " + compassesOn.ToString() + "; map off: maps " + mapsOff.ToString() + ", compasses " + compassesOff.ToString() + "; report: " + reportOff;
		if (mapsOn == 1 && compassesOn == 1 && mapsOff == 0 && compassesOff == 1)
			QM_Log.Info("Test", "QM_SelfTest_KitToggles", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "kit toggles case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! baseKitItems: two US bandages for the medic and one canteen for USSR only; a fresh US medic must carry two more
	//! bandages after the base kit and no extra canteen. The role's list is restored afterwards.
	protected static void RunBaseKitItemsCase()
	{
		QM_Role medic = QM_RoleStore.Get().Find("medic");
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!medic || !us)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit items case: no medic role or no US faction");
			return;
		}

		array<ref QM_BaseKitItem> saved = medic.m_aBaseKitItems;
		medic.m_aBaseKitItems = {};
		QM_BaseKitItem bandages = new QM_BaseKitItem();
		bandages.m_sFaction = "US";
		bandages.m_sPrefab = BANDAGE;
		bandages.m_iCount = 2;
		medic.m_aBaseKitItems.Insert(bandages);
		QM_BaseKitItem canteen = new QM_BaseKitItem();
		canteen.m_sFaction = "USSR";
		canteen.m_sPrefab = CANTEEN;
		medic.m_aBaseKitItems.Insert(canteen);

		ResourceName prefab = QM_RoleService.ResolvePrefab(medic, us, GetGame().GetLoadoutManager());
		IEntity character = Spawn(prefab, Vector(1175, 2, 3290));
		string report;
		bool applied;
		if (character)
			applied = QM_BaseKit.Apply(character, medic, 0, report);

		medic.m_aBaseKitItems = saved;
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit items case: could not spawn " + prefab);
			return;
		}

		int bandageCount = CountPrefab(character, BANDAGE);
		int canteenCount = CountPrefab(character, CANTEEN);
		bool listed = report.Contains("FieldDressing_US_01 2/2") && !report.Contains("Canteen_US_01");
		string result = string.Format("applied=%1, bandages %2, canteens %3, report: %4", applied, bandageCount, canteenCount, report);
		if (applied && bandageCount >= 2 && listed)
			QM_Log.Info("Test", "QM_SelfTest_BaseKitItems", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit items case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Setup radio: the dropdown lists the hand radios of the arsenals; a radio from baseKitItems replaces the one
	//! the US medic spawns with, so the medic carries exactly one radio, the chosen one
	protected static void RunBaseKitRadioCase()
	{
		array<ResourceName> radios = {};
		QM_SetupEditorAttributes.GetRadios(radios);
		string names;
		foreach (ResourceName radio : radios)
		{
			names += " " + FilePath.StripExtension(FilePath.StripPath(radio));
		}

		QM_Role medic = QM_RoleStore.Get().Find("medic");
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		ResourceName chosen;
		foreach (ResourceName radio : radios)
		{
			if (!radio.Contains("ANPRC68"))
				chosen = radio;
		}

		if (!medic || !us || chosen.IsEmpty())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit radio case: no medic, no US or no second radio; radios:" + names);
			return;
		}

		array<ref QM_BaseKitItem> saved = medic.m_aBaseKitItems;
		medic.m_aBaseKitItems = {};
		QM_BaseKitItem item = new QM_BaseKitItem();
		item.m_sPrefab = chosen;
		medic.m_aBaseKitItems.Insert(item);

		IEntity character = Spawn(QM_RoleService.ResolvePrefab(medic, us, GetGame().GetLoadoutManager()), Vector(1175, 2, 3295));
		string report;
		if (character)
			QM_BaseKit.Apply(character, medic, 0, report);

		medic.m_aBaseKitItems = saved;
		if (!character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit radio case: could not spawn the medic");
			return;
		}

		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		int radioCount;
		string carried;
		foreach (IEntity entity : listed)
		{
			if (entity && items.Insert(entity) && entity.FindComponent(SCR_RadioComponent) && !entity.FindComponent(BaseLoadoutClothComponent))
			{
				radioCount++;
				carried += " " + FilePath.StripExtension(FilePath.StripPath(SCR_ResourceNameUtils.GetPrefabName(entity)));
			}
		}

		string result = string.Format("%1 radios in the dropdown:%2; medic with %3 carries %4:%5", radios.Count(), names, FilePath.StripPath(chosen), radioCount, carried);
		if (radioCount == 1 && CountPrefab(character, chosen) == 1)
			QM_Log.Info("Test", "QM_SelfTest_BaseKitRadio", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "base kit radio case: " + result + "; " + report);
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountPrefab(notnull IEntity character, ResourceName prefab)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		int count;
		foreach (IEntity item : listed)
		{
			if (item && items.Insert(item) && SCR_ResourceNameUtils.GetPrefabName(item) == prefab)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Captured base kit: the gear of a rifleman is saved as the medic's US base kit, goes through roles.json
	//! and is applied to a fresh medic. The medic's kit list is restored afterwards.
	protected static void RunCapturedBaseKitCase()
	{
		QM_Role medic = QM_RoleStore.Get().Find("medic");
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		if (!medic || !us)
			return;

		IEntity source = Spawn(RIFLEMAN, Vector(1175, 2, 3295));
		string data = QM_LoadoutApplier.Capture(source);
		if (data.IsEmpty())
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "captured base kit case: capture returned an empty string");
			return;
		}

		array<ref QM_BaseKitEntry> kept = {};
		foreach (QM_BaseKitEntry entry : medic.m_aBaseKits)
		{
			kept.Insert(entry);
		}

		medic.SetBaseKit("US", SCR_ResourceNameUtils.GetPrefabName(source), data);
		QM_RoleStore.Get().Save();
		QM_RoleStore.Get().Reload();
		medic = QM_RoleStore.Get().Find("medic");

		QM_BaseKitEntry reloaded = medic.FindBaseKit("US");
		// Only "gear" goes through the file (review 18 December 2026); the gear must come back unchanged
		bool sameData = reloaded && reloaded.m_sData.IsEmpty() && reloaded.GetGear();

		ResourceName prefab = QM_RoleService.ResolvePrefab(medic, us, GetGame().GetLoadoutManager());
		IEntity character = Spawn(prefab, Vector(1178, 2, 3295));
		string report;
		bool applied = QM_BaseKit.Apply(character, medic, 0, report);

		medic.m_aBaseKits.Clear();
		foreach (QM_BaseKitEntry entry : kept)
		{
			medic.m_aBaseKits.Insert(entry);
		}

		QM_RoleStore.Get().Save();

		QM_Log.Info("Test", "QM_SelfTest_CapturedBaseKit", string.Format("round trip=%1, applied=%2, source %3 items, medic %4 items (%5)", sameData, applied, CountItems(source), CountItems(character), report));
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountItems(IEntity character)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		foreach (IEntity item : listed)
		{
			items.Insert(item);
		}

		return items.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Cost mode auto in Conflict: a locker inside a US base pays from the base stock; a locker outside every base pays nothing and refuses
	protected static void RunConflictCostCase()
	{
		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.Cast(GetGame().GetGameMode());
		Faction us = GetGame().GetFactionManager().GetFactionByKey("US");
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		if (!campaign || !campaign.GetBaseManager() || campaign.GetBaseManager().GetBases(bases, us) == 0)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "Conflict cost case: no US base found");
			return;
		}

		SCR_CampaignMilitaryBaseComponent base = bases[0];
		vector basePosition = base.GetOwner().GetOrigin();
		IEntity locker = Spawn(LOCKER, basePosition + Vector(5, 0, 5));
		IEntity soldier = Spawn(RIFLEMAN, basePosition + Vector(8, 0, 5));
		if (!locker || !soldier)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "Conflict cost case: could not spawn locker or soldier");
			return;
		}

		// The model's cost (stage 2) must equal what vanilla computes from its own text
		string soldierText;
		QM_LoadoutModel soldierGear = QM_LoadoutModel.Capture(soldier, soldierText);
		int cost = QM_CostService.ComputeModelCost(soldierGear, SCR_Faction.Cast(us));
		int vanillaCost = QM_CostService.ComputeCost(soldierText, SCR_Faction.Cast(us));
		if (cost != vanillaCost)
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("Conflict cost case: model cost %1, vanilla cost %2", cost, vanillaCost));
		float before = base.GetSupplies();
		int needed;
		int available;
		bool paid = QM_CostService.TryPay(locker, us, cost, needed, available);
		float after = base.GetSupplies();
		QM_Log.Info("Test", "QM_SelfTest_ConflictCost", string.Format("base %1 (radius %2): paid=%3, cost %4, needed %5, stock %6 -> %7", base.GetBaseName(), base.GetRadius(), paid, cost, needed, before, after));

		float beforeTooExpensive = base.GetSupplies();
		bool paidTooExpensive = QM_CostService.TryPay(locker, us, 100000, needed, available);
		QM_Log.Info("Test", "QM_SelfTest_ConflictTooExpensive", string.Format("cost 100000: paid=%1, stock %2 -> %3 (expected false, unchanged)", paidTooExpensive, beforeTooExpensive, base.GetSupplies()));

		IEntity farLocker = Spawn(LOCKER, Vector(50, 0, 50));
		bool paidFar = QM_CostService.TryPay(farLocker, us, cost, needed, available);
		QM_Log.Info("Test", "QM_SelfTest_ConflictNoStock", string.Format("locker outside every base: paid=%1, available=%2 (expected false, -1)", paidFar, available));
	}

	//------------------------------------------------------------------------------------------------
	//! Capture on one character prefab, apply to another, without the file
	protected static void RunCrossPrefabCase(ResourceName sourcePrefab, ResourceName targetPrefab, vector position)
	{
		IEntity source = Spawn(sourcePrefab, position);
		IEntity target = Spawn(targetPrefab, position + Vector(3, 0, 0));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not spawn the cross-prefab characters");
			return;
		}

		// A soldier of another faction's set gets the player's faction at spawn (SCR_PlayerFactionLoadout.c:21-29)
		FactionAffiliationComponent sourceFaction = FactionAffiliationComponent.Cast(source.FindComponent(FactionAffiliationComponent));
		FactionAffiliationComponent targetFaction = FactionAffiliationComponent.Cast(target.FindComponent(FactionAffiliationComponent));
		if (sourceFaction && targetFaction && sourceFaction.GetAffiliatedFaction())
			targetFaction.SetAffiliatedFactionByKey(sourceFaction.GetAffiliatedFaction().GetFactionKey());

		string data = QM_LoadoutApplier.Capture(source);
		DumpToFile("$profile:Quartermaster/selftest_source.json", data);
		DumpToFile("$profile:Quartermaster/selftest_target_before.json", QM_LoadoutApplier.Capture(target));
		// The model of version 2 (QM_LoadoutModel): converted from the vanilla text, written and read again as "gear"
		string factionKey;
		QM_LoadoutModel model = QM_LoadoutModel.FromVanilla(data, factionKey);
		string json;
		QM_LoadoutModel reread;
		if (model)
		{
			json = model.ToJson();
			reread = QM_LoadoutModel.FromJson(json);
		}

		DumpToFile("$profile:Quartermaster/selftest_source_v2.json", json);
		bool sameAgain = reread && reread.ToJson() == json;
		QM_Log.Info("Test", "QM_SelfTest_Remap", string.Format("%1 -> %2: model %3, %4 items, written and read again unchanged %5", FilePath.StripPath(sourcePrefab), FilePath.StripPath(targetPrefab), model != null, model.m_Root.CountItems(), sameAgain));
		if (!sameAgain)
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout model: written and read again differs (see selftest_source_v2.json)");

		string report;
		bool applied = QM_LoadoutApplier.Apply(target, data, report);
		QM_Log.Info("Test", "QM_SelfTest_Apply", string.Format("cross-prefab apply: %1 (%2); the target/actual check follows", applied, report));
	}

	//------------------------------------------------------------------------------------------------
	//! Clothing whose saved character slot number does not fit (mods number their slots by character prefab and load
	//! order): the first clothing key of the character storage is moved to slot 40, which no soldier has. The item
	//! must land in the slot of its area type again; an unchanged loadout must not be moved at all.
	protected static void RunSlotRemapCase(ResourceName prefab, vector position)
	{
		IEntity source = Spawn(prefab, position);
		IEntity target = Spawn(prefab, position + Vector(3, 0, 0));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "could not spawn the slot remap characters");
			return;
		}

		string data = QM_LoadoutApplier.Capture(source);
		string report;
		bool applied = QM_LoadoutApplier.Apply(target, data, report);
		bool moved = report.Contains("from slot");
		if (!applied || moved)
			QM_Log.Error("Test", "QM_SelfTest_Failed", "slot remap: unchanged loadout applied=" + applied.ToString() + ", moved=" + moved.ToString() + " (" + report + ")");

		// The character storage's first slot key: "slots":{"<n>": after the character inventory storage id
		int storageAt = data.IndexOf("\"id\":\"SCR_CharacterInventoryStorageComponent");
		int slotsAt = -1;
		if (storageAt >= 0)
			slotsAt = data.IndexOfFrom(storageAt, "\"slots\":{\"");

		if (slotsAt < 0)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "slot remap: no character storage slots in the loadout");
			return;
		}

		int keyStart = slotsAt + 10;
		int keyEnd = data.IndexOfFrom(keyStart, "\"");
		string savedKey = QM_Str.Slice(data, keyStart, keyEnd - keyStart);
		string shifted = QM_Str.Slice(data, 0, keyStart) + "40" + QM_Str.Tail(data, keyEnd);

		// Server-captured loadouts hold bare GUIDs: write the moved item's prefab that way
		int prefabAt = shifted.IndexOfFrom(keyStart, "\"prefab\":\"{");
		if (prefabAt >= 0)
		{
			int guidStart = prefabAt + 11;
			int valueEnd = shifted.IndexOfFrom(guidStart, "\"");
			shifted = QM_Str.Slice(shifted, 0, guidStart - 1) + QM_Str.Slice(shifted, guidStart, 16) + QM_Str.Tail(shifted, valueEnd);
		}

		applied = QM_LoadoutApplier.Apply(target, shifted, report);
		moved = report.Contains("from slot 40 to " + savedKey + ";");
		if (applied && moved)
			QM_Log.Info("Test", "QM_SelfTest_SlotRemap", "clothing saved in slot 40 went back to slot " + savedKey + " (" + report + ")");
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "slot remap: applied=" + applied.ToString() + ", moved=" + moved.ToString() + ", expected slot " + savedKey + " (" + report + ")");
	}

	//------------------------------------------------------------------------------------------------
	//! The start check names items no loaded mod provides: one unknown GUID (with a stored name) among known items
	protected static void RunMissingItemsCase()
	{
		QM_Loadout loadout = new QM_Loadout();
		loadout.m_Gear = new QM_LoadoutModel();
		loadout.m_Gear.m_Root.m_sPrefab = RIFLEMAN;
		QM_LoadoutStorage storage = new QM_LoadoutStorage();
		storage.m_sClass = "SCR_CharacterInventoryStorageComponent";
		loadout.m_Gear.m_Root.m_aStorages.Insert(storage);
		for (int slot = 0; slot < 2; slot++)
		{
			QM_LoadoutNode node = new QM_LoadoutNode();
			node.m_iSlot = slot;
			node.m_sPrefab = "{0000000000000BAD}";
			storage.m_aNodes.Insert(node);
		}

		loadout.m_aItemNames.Insert("0000000000000BAD=QM_SelfTest_Missing");
		array<string> missing = {};
		int count = loadout.FindMissingItems(missing);
		if (count == 1 && missing[0] == "QM_SelfTest_Missing")
			QM_Log.Info("Test", "QM_SelfTest_MissingItems", "the start check names the one missing item by its stored name");
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "missing items: " + count + " found, expected 1 named QM_SelfTest_Missing");
	}

	//------------------------------------------------------------------------------------------------
	//! kits.withoutRoles and the base kit toggles: with roles off, a spawn without a QM role gets the automatic base
	//! kit; kits.map off removes the map, kits.compass on keeps the compass. With roles on nothing happens.
	protected static void RunKitWithoutRoleCase(vector position)
	{
		QM_Config config = QM_Config.Get();
		bool rolesBefore = config.m_bRolesEnabled;
		bool withoutBefore = config.m_bKitsWithoutRoles;
		int flagsBefore = config.GetKitItemFlags();

		IEntity untouched = Spawn(RIFLEMAN, position);
		IEntity character = Spawn(RIFLEMAN, position + Vector(3, 0, 0));
		if (!untouched || !character)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "kit without role case: could not spawn the characters");
			return;
		}

		int itemsBefore = CountItems(untouched);
		config.SetSettingBool("roles.enabled", true);
		config.SetSettingBool("kits.withoutRoles", true);
		QM_BaseKit.ApplyWithoutRole(untouched, 0, null, null);
		bool rolesOnKeeps = CountItems(untouched) == itemsBefore;

		config.SetSettingBool("roles.enabled", false);
		config.SetKitItemFlags(QM_Config.KIT_COMPASS | QM_Config.KIT_RADIO);
		QM_BaseKit.ApplyWithoutRole(character, 0, null, null);
		int maps = CountWith(character, SCR_MapGadgetComponent);
		int compasses = CountWith(character, SCR_CompassComponent);
		int itemsAfter = CountItems(character);

		config.SetSettingBool("roles.enabled", rolesBefore);
		config.SetSettingBool("kits.withoutRoles", withoutBefore);
		config.SetKitItemFlags(flagsBefore);

		string result = "roles on leaves the gear " + rolesOnKeeps.ToString() + ", items " + itemsBefore.ToString() + " -> " + itemsAfter.ToString() + ", maps " + maps.ToString() + ", compasses " + compasses.ToString();
		if (rolesOnKeeps && itemsAfter < itemsBefore && maps == 0 && compasses >= 1)
			QM_Log.Info("Test", "QM_SelfTest_KitWithoutRole", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "kit without role case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Uniform override (Ben, 11 December 2026): with camo.override on and a USSR set for US, the scenario's US loadout
	//! (no QM role) and the US role slots give soldiers of that set; off gives the scenario's soldier again
	protected static void RunCamoOverrideCase()
	{
		QM_Config config = QM_Config.Get();
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		bool overrideBefore = config.m_bCamoOverride;
		array<string> setsBefore = {};
		setsBefore.Copy(config.m_aCamoSets);

		// The first USSR set with a rifleman (not every set has every role)
		array<string> values = {};
		array<string> names = {};
		QM_SetupEditorAttributes.GetCamoSets("US", "USSR", values, names);
		string value, folder, sourceKey;
		foreach (string candidate : values)
		{
			QM_SetupEditorAttributes.ParseSet(candidate, "US", sourceKey, folder);
			if (!QM_SetupEditorAttributes.FindSoldier(sourceKey, folder, "ROLE_RIFLEMAN").IsEmpty())
			{
				value = candidate;
				break;
			}
		}

		SCR_FactionPlayerLoadout scenario;
		foreach (SCR_BasePlayerLoadout loadout : loadoutManager.GetPlayerLoadouts())
		{
			SCR_FactionPlayerLoadout factionLoadout = SCR_FactionPlayerLoadout.Cast(loadout);
			if (factionLoadout && !QM_RoleSlotLoadout.Cast(loadout) && !SCR_PlayerArsenalLoadout.Cast(loadout) && factionLoadout.GetFactionKey() == "US")
			{
				scenario = factionLoadout;
				break;
			}
		}

		if (value.IsEmpty() || !scenario)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "camouflage override case: no USSR set with a rifleman or no US scenario loadout");
			return;
		}

		config.SetSettingBool("camo.override", true);
		config.SetCamoSet("US", value);
		QM_RoleService.PublishRoles();
		ResourceName mapped = scenario.GetLoadoutResource();
		int slots, slotsMapped;
		foreach (SCR_BasePlayerLoadout each : loadoutManager.GetPlayerLoadouts())
		{
			QM_RoleSlotLoadout slot = QM_RoleSlotLoadout.Cast(each);
			if (!slot || slot.GetFactionKey() != "US")
				continue;

			slots++;
			if (QM_SetupEditorAttributes.FolderOf(slot.GetLoadoutResource()) == folder)
				slotsMapped++;
		}

		config.SetSettingBool("camo.override", false);
		QM_Camo.Publish_S();
		ResourceName kept = scenario.GetLoadoutResource();

		config.SetSettingBool("camo.override", overrideBefore);
		config.m_aCamoSets.Copy(setsBefore);
		QM_RoleService.PublishRoles();

		string result = "set " + value + ": no role " + FilePath.StripPath(mapped) + ", off " + FilePath.StripPath(kept) + ", US role slots " + slotsMapped.ToString() + "/" + slots.ToString();
		if (QM_SetupEditorAttributes.FolderOf(mapped) == folder && QM_SetupEditorAttributes.FolderOf(kept) != folder && slotsMapped == slots)
			QM_Log.Info("Test", "QM_SelfTest_CamoOverride", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "camouflage override case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Uniform sets of all factions: US may choose the sets of other factions ("USSR|folder"), and a set of another
	//! faction finds that faction's rifleman
	protected static void RunCamoChoicesCase()
	{
		SCR_Faction us = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey("US"));
		array<string> values = {};
		array<string> names = {};
		int count = QM_SetupEditorAttributes.GetCamoChoices(us, values, names);
		int own, foreign;
		string foreignName, sourceKey, folder;
		ResourceName rifleman;
		foreach (int i, string value : values)
		{
			if (!value.Contains(QM_SetupEditorAttributes.SET_SEPARATOR))
			{
				own++;
				continue;
			}

			foreign++;
			if (!rifleman.IsEmpty() || !value.StartsWith("USSR" + QM_SetupEditorAttributes.SET_SEPARATOR))
				continue;

			// Not every set has every role (USSR_Army/KLMK has no rifleman): the first USSR set that has one
			QM_SetupEditorAttributes.ParseSet(value, "US", sourceKey, folder);
			rifleman = QM_SetupEditorAttributes.FindSoldier(sourceKey, folder, "ROLE_RIFLEMAN");
			foreignName = names[i];
		}

		string result = count.ToString() + " sets for US (" + own.ToString() + " own, " + foreign.ToString() + " of other factions); " + foreignName + " -> " + FilePath.StripPath(rifleman);
		if (own >= 1 && foreign >= 1 && sourceKey == "USSR" && !rifleman.IsEmpty())
			QM_Log.Info("Test", "QM_SelfTest_CamoChoices", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "camouflage choices case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	protected static int CountWith(notnull IEntity character, typename componentType)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> items = {};
		manager.GetItems(items);
		set<IEntity> found = new set<IEntity>();
		foreach (IEntity item : items)
		{
			if (item && item.FindComponent(componentType))
				found.Insert(item);
		}

		return found.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Lenient and strict apply (stage 2, Ben 11 December 2026): an item no loaded mod provides is added to the jacket.
	//! Lenient: the loadout goes on, the one item is skipped and named, the target/actual check expects it missing.
	//! Strict: the apply fails and the previous gear is back.
	protected static void RunLenientCase(ResourceName prefab, vector position)
	{
		IEntity source = Spawn(prefab, position);
		IEntity target = Spawn(prefab, position + Vector(3, 0, 0));
		if (!source || !target)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "lenient case: could not spawn the characters");
			return;
		}

		string sourceText;
		QM_LoadoutModel gear = QM_LoadoutModel.Capture(source, sourceText);
		QM_LoadoutNode jacket;
		foreach (QM_LoadoutStorage storage : gear.m_Root.m_aStorages)
		{
			if (storage.m_sClass != "SCR_CharacterInventoryStorageComponent")
				continue;

			foreach (QM_LoadoutNode node : storage.m_aNodes)
			{
				if (!node.m_aStorages.IsEmpty() && node.m_sArea.Contains("Jacket"))
					jacket = node;
			}
		}

		if (!jacket)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "lenient case: the captured soldier has no jacket with a storage");
			return;
		}

		QM_LoadoutNode missing = new QM_LoadoutNode();
		missing.m_iSlot = 90;
		missing.m_sPrefab = "{0000000000000BAD}";
		jacket.m_aStorages[0].m_aNodes.Insert(missing);

		string report;
		bool lenientApplied = QM_LoadoutApplier.ApplyModel(target, gear, string.Empty, report, 0, true);
		int skipped = QM_LoadoutApplier.GetSkippedCount();
		bool lenientOk = lenientApplied && skipped == 1 && report.Contains("skipped 1");

		string before;
		QM_LoadoutModel beforeStrict = QM_LoadoutModel.Capture(target, before);
		string strictReport;
		bool strictApplied = QM_LoadoutApplier.ApplyModel(target, gear, string.Empty, strictReport, 0, false);
		string after;
		QM_LoadoutModel afterStrict = QM_LoadoutModel.Capture(target, after);
		bool strictOk = !strictApplied && QM_LoadoutApplier.WasGearUnchanged() && beforeStrict && afterStrict && beforeStrict.ToJson() == afterStrict.ToJson();

		string result = "lenient applied " + lenientApplied.ToString() + ", skipped " + skipped.ToString() + " (" + report + "); strict refused and unchanged " + strictOk.ToString() + " (" + strictReport + ")";
		if (lenientOk && strictOk)
			QM_Log.Info("Test", "QM_SelfTest_Lenient", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "lenient case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Reload at runtime: a roles.json that does not parse keeps the old roles; after restoring it, every file
	//! reloads. The file is copied aside first and put back (FileIO.CopyFile, as SCR_FileIOHelper.c:226).
	protected static void RunConfigReloadCase()
	{
		string backup = QM_Paths.ROLES + ".selftest";
		FileIO.DeleteFile(backup);
		if (!FileIO.CopyFile(QM_Paths.ROLES, backup))
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "config reload case: could not copy roles.json aside");
			return;
		}

		int before = QM_RoleStore.Get().GetRoles().Count();
		DumpToFile(QM_Paths.ROLES, "{ \"roles\": [ broken");
		bool brokenLoaded = QM_RoleStore.ReloadFile();
		int kept = QM_RoleStore.Get().GetRoles().Count();

		// Deleted first: whether CopyFile overwrites is not documented
		FileIO.DeleteFile(QM_Paths.ROLES);
		bool restored = FileIO.CopyFile(backup, QM_Paths.ROLES);
		FileIO.DeleteFile(backup);

		string refused;
		bool allLoaded = QM_ConfigReload.ReloadAll_S(0, refused);
		int after = QM_RoleStore.Get().GetRoles().Count();

		string result = string.Format("broken roles.json refused=%1, roles kept %2/%3, restored=%4, reload all=%5 (refused: %6), roles after %7", !brokenLoaded, kept, before, restored, allLoaded, refused, after);
		if (!brokenLoaded && kept == before && restored && allLoaded && after == before)
			QM_Log.Info("Test", "QM_SelfTest_ConfigReload", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "config reload case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Settings page (10 December 2026): gm.rights switches give "all" / a list / "none", spawn.radioBackpack takes
	//! its text, and a reload without quartermaster.json keeps a live value. Values are put back at the end.
	protected static void RunSettingsSaveCase()
	{
		QM_Config config = QM_Config.Get();
		bool settings = config.GetSettingBool("gm.rights.settings");
		bool editLocker = config.GetSettingBool("gm.rights.editLocker");
		bool changeRole = config.GetSettingBool("gm.rights.changeRole");
		string radio = config.GetSettingText("spawn.radioBackpack");
		int cooldown = config.GetSettingInt("locker.defaultCooldownSec");

		config.SetSettingBool("gm.rights.editLocker", true);
		config.SetSettingBool("gm.rights.changeRole", true);
		config.SetSettingBool("gm.rights.settings", true);
		bool allOn = config.HasGmRight(QM_Config.GM_ALL) && config.m_aGmRights.Count() == 1 && config.m_aGmRights[0] == QM_Config.GM_ALL;
		config.SetSettingBool("gm.rights.settings", false);
		bool partial = config.HasGmRight(QM_Config.GM_EDIT_LOCKER) && !config.HasGmRight(QM_Config.GM_SETTINGS) && config.m_aGmRights.Count() == 2;
		config.SetSettingBool("gm.rights.editLocker", false);
		config.SetSettingBool("gm.rights.changeRole", false);
		bool none = config.m_aGmRights.Count() == 1 && config.m_aGmRights[0] == QM_Config.GM_NONE;

		config.SetSettingText("spawn.radioBackpack", "faction");
		bool radioSet = config.GetSettingText("spawn.radioBackpack") == "faction";

		// A live value survives a reload without quartermaster.json (the setup page's reload)
		config.SetSettingInt("locker.defaultCooldownSec", cooldown + 7);
		string refused;
		QM_ConfigReload.ReloadAll_S(0, refused, false);
		bool kept = QM_Config.Get().GetSettingInt("locker.defaultCooldownSec") == cooldown + 7;

		config = QM_Config.Get();
		config.SetSettingInt("locker.defaultCooldownSec", cooldown);
		config.SetSettingText("spawn.radioBackpack", radio);
		config.SetSettingBool("gm.rights.editLocker", editLocker);
		config.SetSettingBool("gm.rights.changeRole", changeRole);
		config.SetSettingBool("gm.rights.settings", settings);

		string result = string.Format("gm.rights all=%1 partial=%2 none=%3, radioBackpack=%4, live value kept by reload without config=%5", allOn, partial, none, radioSet, kept);
		if (allOn && partial && none && radioSet && kept)
			QM_Log.Info("Test", "QM_SelfTest_SettingsSave", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "settings save case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Settings table (review item 7, 22 December 2026): choices are read without regard to case and stored as the
	//! table spells them, unknown values and wrong types are refused, numbers are clamped, every choice on the page
	//! comes from the table, and quartermaster.json written and read again gives the same settings. Values are put
	//! back and the file written again at the end.
	protected static void RunSettingTableCase()
	{
		QM_Config config = QM_Config.Get();
		string before = config.Summary();
		string guard = config.GetSettingText("arsenal.guard");
		string fallback = config.m_sItemRuleFallback;
		int slots = config.GetSettingInt("locker.slots");
		bool menu = config.GetSettingBool("locker.menu");

		bool caseFolded = config.SetSettingText("arsenal.guard", "LOG") && config.GetSettingText("arsenal.guard") == QM_Config.GUARD_LOG && config.m_sArsenalGuard == QM_Config.GUARD_LOG;
		bool unknownRefused = !config.SetSettingText("arsenal.guard", "maybe") && config.m_sArsenalGuard == QM_Config.GUARD_LOG;
		bool spelled = config.SetSettingText("sources.itemRuleFallback", "LOCKALL") && config.m_sItemRuleFallback == QM_Config.ITEM_RULE_FALLBACK_LOCK_ALL;
		bool wrongType = !config.SetSettingBool("arsenal.guard", true) && !config.SetSettingText("locker.menu", "true") && !config.SetSettingInt("cost.mode", 1);
		config.SetSettingInt("locker.slots", 999);
		bool clampHigh = config.m_iLockerSlots == QM_Config.LOCKER_SLOTS_MAX;
		config.SetSettingInt("locker.slots", 0);
		bool clampLow = config.m_iLockerSlots == 1;

		array<string> choices = {};
		QM_SettingsEditorAttributes.GetChoices("arsenal.enemyWeapons", choices);
		bool pageChoices = choices.Count() == 3 && choices[1] == QM_Config.ENEMY_PICKUP;

		// Written and read again: the same settings
		config.SetSettingBool("locker.menu", !menu);
		config.SetSettingInt("locker.slots", 33);
		string written = config.Summary();
		bool saved = config.SaveWithBackup() && QM_Config.ReloadFile();
		string read = QM_Config.Get().Summary();
		bool roundTrip = saved && read == written;

		config = QM_Config.Get();
		config.SetSettingText("arsenal.guard", guard);
		config.SetSettingText("sources.itemRuleFallback", fallback);
		config.SetSettingInt("locker.slots", slots);
		config.SetSettingBool("locker.menu", menu);
		bool restored = config.SaveWithBackup() && config.Summary() == before;

		string result = string.Format("case folded %1, unknown refused %2, spelled as table %3, wrong type refused %4, clamped %5/%6, page choices %7, file round trip %8, restored %9", caseFolded, unknownRefused, spelled, wrongType, clampHigh, clampLow, pageChoices, roundTrip, restored);
		if (caseFolded && unknownRefused && spelled && wrongType && clampHigh && clampLow && pageChoices && roundTrip && restored)
			QM_Log.Info("Test", "QM_SelfTest_SettingTable", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "setting table case: " + result + "; written: " + written + "; read: " + read);
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout management: two test loadouts, the second moved up, switched off (no longer offered, still listed
	//! for the admin, still off after a reload), renamed; both removed again
	protected static void RunLoadoutManageCase()
	{
		QM_LoadoutStore store = QM_LoadoutStore.Get();
		QM_Loadout first = store.Add("SelfTest Manage A", "US", RIFLEMAN, MINIMAL_LOADOUT);
		// B is for two factions: moving it in the US list must pass A (the old Move compared the whole faction text)
		QM_Loadout second = store.Add("SelfTest Manage B", "US, BWAR", RIFLEMAN, MINIMAL_LOADOUT);
		if (!first || !second)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout management case: could not add the test loadouts");
			return;
		}

		string idA = first.m_sId;
		string idB = second.m_sId;
		bool moved = store.Move(idB, -1, "US");
		array<QM_Loadout> all = {};
		store.GetForFaction("US", int.MAX, all, true);
		bool order = all.Find(store.Find(idB)) == all.Find(store.Find(idA)) - 1;
		bool lastDown = !store.Move(all[all.Count() - 1].m_sId, 1, "US");

		bool switched = store.SetActive(idB, false);
		array<QM_Loadout> active = {};
		store.GetForFaction("US", int.MAX, active);
		bool hidden = !active.Contains(store.Find(idB));
		store.Reload();
		bool keptOff = store.Find(idB) && !store.Find(idB).m_bActive;
		// The edit dialog writes name, factions and roles in one (MANAGE_EDIT)
		array<string> editRoles = {"mg", "at"};
		bool renamed = store.Edit(idB, "SelfTest Renamed", "US, USSR", editRoles);
		store.Reload();
		QM_Loadout edited = store.Find(idB);
		renamed = renamed && edited && edited.m_sName == "SelfTest Renamed" && edited.IsForFaction("USSR") && edited.m_aRoles.Count() == 2 && edited.m_aRoles[1] == "at";
		bool removed = store.Remove(idA) && store.Remove(idB);

		string result = string.Format("moved %1, order %2, last cannot go down %3, off %4, hidden from offers %5, off after reload %6, renamed %7, removed %8", moved, order, lastDown, switched, hidden, keptOff, renamed, removed);
		if (moved && order && lastDown && switched && hidden && keptOff && renamed && removed)
			QM_Log.Info("Test", "QM_SelfTest_LoadoutManage", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "loadout management case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Arsenal browser rules over a profile that allows grenades: on for everyone, off for the profile, the profile's
	//! own on over off for everyone, off for everyone without a profile, extra items for an item of another faction,
	//! back to default (design: Arsenal browser)
	protected static void RunArsenalBrowserCase()
	{
		QM_ArsenalBrowser browser = new QM_ArsenalBrowser();
		array<ResourceName> m16 = {US_M16};
		array<ResourceName> m67 = {US_M67};
		array<ResourceName> canteen = {CANTEEN};
		array<ResourceName> saline = {SALINE};
		array<ResourceName> ak74 = {USSR_AK74};
		string id = "selftest_browser";
		browser.SetRules(m16, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_ON);
		browser.SetRules(m67, "US", id, QM_ArsenalBrowser.SET_OFF);
		browser.SetRules(canteen, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_OFF);
		browser.SetRules(canteen, "US", id, QM_ArsenalBrowser.SET_ON);
		browser.SetRules(saline, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_OFF);
		browser.SetRules(ak74, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_ON);

		QM_RuleContext context = new QM_RuleContext();
		browser.GetEveryoneDeny(context.m_NoProfileDeny);
		QM_RuleProfile profile = NewGrenadeProfile(id);
		map<string, ref QM_RuleProfile> profiles = new map<string, ref QM_RuleProfile>();
		profiles.Set(id, profile);
		browser.FoldInto(profiles);

		string reason;
		// On for everyone holds for every role below it (cascade): the grenade profile takes the rifle too
		bool m16On = QM_RuleEngine.Evaluate(profile, context, US_M16, reason, "US");
		bool m67Off = !QM_RuleEngine.Evaluate(profile, context, US_M67, reason, "US");
		bool canteenOwn = QM_RuleEngine.Evaluate(profile, context, CANTEEN, reason, "US");
		bool salineNoProfile = !QM_RuleEngine.Evaluate(null, context, SALINE, reason, "US");
		bool m16NoProfile = QM_RuleEngine.Evaluate(null, context, US_M16, reason, "US");
		bool extra = browser.GetExtraSpec().Contains("US|" + USSR_AK74) && !browser.GetExtraSpec().Contains(US_M16);

		// On for the profile overrides its categories; default hands it back to them
		browser.SetRules(m16, "US", id, QM_ArsenalBrowser.SET_ON);
		QM_RuleProfile own = NewGrenadeProfile(id);
		profiles.Set(id, own);
		browser.FoldInto(profiles);
		bool m16Own = QM_RuleEngine.Evaluate(own, context, US_M16, reason, "US");
		browser.SetRules(m16, "US", id, QM_ArsenalBrowser.SET_DEFAULT);
		QM_RuleProfile fresh = NewGrenadeProfile(id);
		profiles.Set(id, fresh);
		browser.FoldInto(profiles);
		// Default hands the role back to the level above: the M16 is on for everyone
		bool m16Default = m16Own && QM_RuleEngine.Evaluate(fresh, context, US_M16, reason, "US");

		// Cascade: a role's own off is reset by a switch for everyone, unless arsenal.preserveRoleOverrides
		QM_Config config = QM_Config.Get();
		bool preserveBefore = config.m_bArsenalPreserveRoleOverrides;
		config.SetSettingBool("arsenal.preserveRoleOverrides", false);
		browser.SetRules(m67, "US", id, QM_ArsenalBrowser.SET_OFF);
		browser.SetRules(m67, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_ON);
		QM_RuleProfile cascaded = NewGrenadeProfile(id);
		profiles.Set(id, cascaded);
		browser.FoldInto(profiles);
		bool reset = QM_RuleEngine.Evaluate(cascaded, context, US_M67, reason, "US");
		config.SetSettingBool("arsenal.preserveRoleOverrides", true);
		browser.SetRules(m67, "US", id, QM_ArsenalBrowser.SET_OFF);
		browser.SetRules(m67, "US", QM_ArsenalBrowser.EVERYONE, QM_ArsenalBrowser.SET_ON);
		QM_RuleProfile preserved = NewGrenadeProfile(id);
		profiles.Set(id, preserved);
		browser.FoldInto(profiles);
		bool kept = !QM_RuleEngine.Evaluate(preserved, context, US_M67, reason, "US");
		config.SetSettingBool("arsenal.preserveRoleOverrides", preserveBefore);
		bool cascade = reset && kept;

		// Extra item into the US crate and out again when its line is gone
		string spec = QM_ExtraItems.LoadSpec();
		bool before = QM_ArsenalBrowser.IsInCrate(USSR_AK74, "US");
		QM_ExtraItems.Apply(spec + "US|" + USSR_AK74 + ":noammo\n");
		bool added = QM_ArsenalBrowser.IsInCrate(USSR_AK74, "US");
		QM_ExtraItems.Apply(spec);
		bool taken = !QM_ArsenalBrowser.IsInCrate(USSR_AK74, "US");
		bool crate = !before && added && taken;

		string result = string.Format("on for everyone reaches the role %1, off for the profile %2, profile on over everyone off %3, off without a profile %4, untouched without a profile %5, extra item %6, profile on and back to default %7, into the crate and out again %8, cascade reset %9",
			m16On, m67Off, canteenOwn, salineNoProfile, m16NoProfile, extra, m16Default, crate, cascade);
		if (m16On && m67Off && canteenOwn && salineNoProfile && m16NoProfile && extra && m16Default && crate && cascade)
			QM_Log.Info("Test", "QM_SelfTest_ArsenalBrowser", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "arsenal browser case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	//! Other arsenal menus (Bacon Loadout Editor) and weapon racks: the list of the US arsenal, filtered as a client
	//! with a grenades-only profile filters it, keeps the grenade and drops the rifle; the rack filter drops what is
	//! off for everyone. Also measures the client filter.
	protected static void RunRoleManagerCase()
	{
		// On the default catalog in memory: no file is written
		QM_RoleStore store = QM_RoleStore.CreateDefault();
		array<ref QM_Role> roles = store.GetRoles();
		if (roles.Count() < 3)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", string.Format("role manager case: default catalog has %1 roles", roles.Count()));
			return;
		}

		int start = System.GetTickCount();
		QM_Role source = roles[1];
		string error;
		QM_Role copy = QM_RoleManager.AddCopy(store, source.m_sId, "Selftest | Copy", error);
		QM_Role second = QM_RoleManager.AddCopy(store, source.m_sId, "Selftest | Copy", error);
		bool copyOk = copy && second && roles[2] == second && roles[3] == copy && copy.m_sId != second.m_sId && copy.m_sName == "Selftest / Copy";
		copyOk = copyOk && copy.m_sFaction == source.m_sFaction && copy.m_sIconLabel == source.m_sIconLabel;
		copyOk = copyOk && (source.m_sWhitelist.IsEmpty() || copy.m_sWhitelist == copy.m_sId);

		string setLimit = QM_RoleManager.SetField(store, copy.m_sId, QM_RoleManager.FIELD_LIMIT, "3");
		string setBadIcon = QM_RoleManager.SetField(store, copy.m_sId, QM_RoleManager.FIELD_ICON, "NOT_A_LABEL");
		string setFaction = QM_RoleManager.SetField(store, copy.m_sId, QM_RoleManager.FIELD_FACTION, "US");
		string setBadSoldier = QM_RoleManager.SetField(store, copy.m_sId, QM_RoleManager.FIELD_SOLDIER, RIFLEMAN + "x");
		bool setOk = setLimit.IsEmpty() && copy.m_iLimit == 3 && !setBadIcon.IsEmpty() && setFaction.IsEmpty() && !setBadSoldier.IsEmpty();

		QM_RoleManager.Move(store, copy.m_sId, -1);
		bool moveOk = roles[2] == copy;
		int count = roles.Count();
		string deleted = QM_RoleManager.Delete(store, second.m_sId);
		bool deleteOk = deleted.IsEmpty() && roles.Count() == count - 1 && !store.Find(second.m_sId);
		string encoded = QM_RoleManager.Encode(store, string.Empty);
		array<string> lines = {};
		encoded.Split("\n", lines, false);
		bool encodeOk = lines.Count() == roles.Count() + 2;

		bool ok = copyOk && setOk && moveOk && deleteOk && encodeOk;
		string text = string.Format("copy %1 (id %2), fields %3, move %4, delete %5, list %6 lines in %7 ms",
			copyOk, copy.m_sId, setOk, moveOk, deleteOk, lines.Count(), System.GetTickCount() - start);
		if (ok)
			QM_Log.Info("Test", "QM_SelfTest_RoleManager", text);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "role manager case: " + text + " / " + setLimit + setBadIcon + setFaction + setBadSoldier + deleted);
	}

	//------------------------------------------------------------------------------------------------
	//! The role manager's files: a copied role gets its own profile read from the source's whitelist.json profile
	//! (arsenal.json "base"), a deleted role switches off loadouts only for it. roles.json and arsenal.json are restored.
	protected static void RunRoleManagerFileCase()
	{
		string rolesAside = QM_Paths.ROLES + ".selftest";
		string arsenalAside = QM_Paths.ARSENAL + ".selftest";
		string whitelistAside = QM_Paths.WHITELIST + ".selftest";
		bool hadArsenal = FileIO.FileExists(QM_Paths.ARSENAL);
		FileIO.DeleteFile(rolesAside);
		FileIO.DeleteFile(arsenalAside);
		FileIO.DeleteFile(whitelistAside);
		if (!FileIO.CopyFile(QM_Paths.ROLES, rolesAside) || !FileIO.CopyFile(QM_Paths.WHITELIST, whitelistAside) || (hadArsenal && !FileIO.CopyFile(QM_Paths.ARSENAL, arsenalAside)))
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "role manager file case: could not copy roles.json, whitelist.json or arsenal.json aside");
			return;
		}

		// A whitelist.json profile for the rifleman of the default catalog
		DumpToFile(QM_Paths.WHITELIST, "{ \"version\": 1, \"profiles\": { \"rifleman\": { \"primary\": { \"categories\": [\"rifle\"] } } } }");
		QM_RuleStore.ReloadFile();

		QM_RoleStore store = QM_RoleStore.LoadCopy();
		QM_Role source;
		if (store)
		{
			foreach (QM_Role role : store.GetRoles())
			{
				if (!source && !role.m_sWhitelist.IsEmpty() && QM_RuleStore.Get().FindProfile(role.m_sWhitelist))
					source = role;
			}
		}

		if (!source)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "role manager file case: no role uses the test profile 'rifleman'");
			FileIO.DeleteFile(QM_Paths.WHITELIST);
			FileIO.CopyFile(whitelistAside, QM_Paths.WHITELIST);
			FileIO.DeleteFile(rolesAside);
			FileIO.DeleteFile(arsenalAside);
			FileIO.DeleteFile(whitelistAside);
			QM_RuleStore.ReloadFile();
			return;
		}

		string error;
		QM_Role made = QM_RoleManager.AddCopy(store, source.m_sId, "Selftest Copy", error);
		bool written = made && store.Save() && QM_ArsenalBrowser.Get().CopyProfile(source.m_sWhitelist, made.m_sId);
		QM_RoleStore.ReloadFile();
		QM_ArsenalBrowser.ReloadFile();
		QM_RuleStore.ReloadFile();
		bool profileOk = written && QM_RuleStore.Get().FindProfile(made.m_sId) != null && QM_ArsenalBrowser.Get().GetBase(made.m_sId) == source.m_sWhitelist;

		// Loadouts: one only for the new role (switched off, roles kept), one shared (loses the ID)
		bool forgetOk;
		if (made)
		{
			QM_LoadoutStore loadouts = QM_LoadoutStore.Get();
			QM_Loadout only = loadouts.Add("SelfTest Role Only", "US", RIFLEMAN, MINIMAL_LOADOUT, {made.m_sId});
			QM_Loadout shared = loadouts.Add("SelfTest Role Shared", "US", RIFLEMAN, MINIMAL_LOADOUT, {made.m_sId, source.m_sId});
			if (only && shared)
			{
				string onlyId = only.m_sId;
				string sharedId = shared.m_sId;
				int switchedOff = loadouts.ForgetRole(made.m_sId);
				loadouts.Reload();
				QM_Loadout onlyAfter = loadouts.Find(onlyId);
				QM_Loadout sharedAfter = loadouts.Find(sharedId);
				forgetOk = switchedOff == 1 && onlyAfter && !onlyAfter.m_bActive && onlyAfter.IsForRole(made.m_sId);
				forgetOk = forgetOk && sharedAfter && sharedAfter.m_bActive && !sharedAfter.IsForRole(made.m_sId) && sharedAfter.IsForRole(source.m_sId);
				loadouts.Remove(onlyId);
				loadouts.Remove(sharedId);
			}
		}

		FileIO.DeleteFile(QM_Paths.ROLES);
		bool restored = FileIO.CopyFile(rolesAside, QM_Paths.ROLES);
		FileIO.DeleteFile(QM_Paths.ARSENAL);
		if (hadArsenal)
			restored = FileIO.CopyFile(arsenalAside, QM_Paths.ARSENAL) && restored;

		FileIO.DeleteFile(QM_Paths.WHITELIST);
		restored = FileIO.CopyFile(whitelistAside, QM_Paths.WHITELIST) && restored;
		FileIO.DeleteFile(rolesAside);
		FileIO.DeleteFile(arsenalAside);
		FileIO.DeleteFile(whitelistAside);
		string refused;
		QM_ConfigReload.ReloadAll_S(0, refused);
		bool gone = made && !QM_RuleStore.Get().FindProfile(made.m_sId);

		string result = string.Format("copy of %1 has its own profile %2 (written %3), loadouts forgotten %4, files restored %5, profile gone after restore %6", source.m_sId, profileOk, written, forgetOk, restored, gone);
		if (profileOk && forgetOk && restored && gone)
			QM_Log.Info("Test", "QM_SelfTest_RoleManager", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "role manager file case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	protected static void RunOtherMenuFilterCase()
	{
		SCR_EntityCatalogManagerComponent catalogs = SCR_EntityCatalogManagerComponent.GetInstance();
		SCR_Faction us = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey("US"));
		if (!catalogs || !us)
		{
			QM_Log.Error("Test", "QM_SelfTest_Failed", "other menu filter case: no catalog manager or no US faction");
			return;
		}

		array<SCR_ArsenalItem> items = {};
		catalogs.GetFactionArsenalItems(items, us);
		int total = items.Count();
		array<SCR_ArsenalItem> rack = {};
		rack.Copy(items);

		// The rules a client gets (QM_ClientRules.EncodeFor): guard remove, faction US, the grenades-only profile
		QM_ClientRules.OnReceived(string.Format("%1;0;1;;0;0;US;~%2", QM_Config.GUARD_REMOVE, NewGrenadeProfile("selftest_menu").Encode()));
		int start = System.GetTickCount();
		QM_ArsenalTiming.FilterItems(items);
		int ms = System.GetTickCount() - start;
		QM_ClientRules.OnReceived(string.Empty);

		bool grenadeKept;
		bool rifleGone = true;
		foreach (SCR_ArsenalItem item : items)
		{
			if (item.GetItemResourceName() == US_M67)
				grenadeKept = true;

			if (item.GetItemResourceName() == US_M16)
				rifleGone = false;
		}

		set<string> off = new set<string>();
		off.Insert(QM_LoadoutApplier.ToGuid(US_M16));
		QM_ArsenalTiming.RemoveGuids(rack, off);
		bool rackDropped = rack.Count() == total - 1;

		string result = string.Format("US arsenal %1 items, %2 left for the grenades profile in %3 ms: grenade kept %4, rifle gone %5; rack without the rifle switched off for everyone %6",
			total, items.Count(), ms, grenadeKept, rifleGone, rackDropped);
		if (total > 0 && grenadeKept && rifleGone && rackDropped)
			QM_Log.Info("Test", "QM_SelfTest_OtherMenus", result);
		else
			QM_Log.Error("Test", "QM_SelfTest_Failed", "other menu filter case: " + result);
	}

	//------------------------------------------------------------------------------------------------
	protected static QM_RuleProfile NewGrenadeProfile(string id)
	{
		QM_RuleProfile profile = new QM_RuleProfile();
		profile.m_sId = id;
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = "equipment";
		group.m_aCategories.Insert(QM_ItemCategory.GRENADE);
		profile.m_aGroups.Insert(group);
		return profile;
	}

	//------------------------------------------------------------------------------------------------
	protected static void DumpToFile(string path, string content)
	{
		FileHandle file = FileIO.OpenFile(path, FileMode.WRITE);
		if (!file)
			return;

		file.Write(content);
		file.Close();
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity Spawn(ResourceName prefab, vector position)
	{
		EntitySpawnParams spawnParams = new EntitySpawnParams();
		spawnParams.TransformMode = ETransformMode.WORLD;
		spawnParams.Transform[3] = position;
		return GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetGame().GetWorld(), spawnParams);
	}
}

//! Self-test provider: one profile that allows grenades only
class QM_SelfTestItemRuleProvider : QM_ItemRuleProvider
{
	ref QM_RuleProfile m_Profile;

	//------------------------------------------------------------------------------------------------
	void QM_SelfTestItemRuleProvider()
	{
		m_Profile = new QM_RuleProfile();
		m_Profile.m_sId = "selftest";
		QM_RuleGroup group = new QM_RuleGroup();
		group.m_sName = "grenades";
		group.m_aCategories.Insert(QM_ItemCategory.GRENADE);
		m_Profile.m_aGroups.Insert(group);
	}

	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "QM self-test";
	}

	//------------------------------------------------------------------------------------------------
	override QM_RuleProfile GetProfile(int playerId, QM_Role role, string factionKey)
	{
		return m_Profile;
	}
}

//------------------------------------------------------------------------------------------------
//! Self-test only (RunModTypeCase): gives a catalog item another arsenal type. \return the type it had.
//! The attribute line repeats vanilla SCR_ArsenalItem.c:1; without it no catalog loads its arsenal data.
[BaseContainerProps(configRoot: true), BaseContainerCustomCheckIntTitleField("m_bEnabled", "Arsenal Data", "DISABLED - Arsenal Data", 1)]
modded class SCR_ArsenalItem
{
	int QM_SetTypeForTest(int type)
	{
		int before = m_eItemType;
		m_eItemType = type;
		return before;
	}
}

modded class QM_ItemDatabase
{
	//! \return the mod types before
	static int QM_SetModTypeForTest(ResourceName prefab, int type, int others = -1)
	{
		QM_ItemDatabase database = Get();
		int before = database.m_iModTypes;
		if (others < 0)
			others = before;

		database.m_iModTypes = others | type;
		database.Find(prefab).m_bModType = type != 0;
		return before;
	}
}
#endif
