//! Setup assistant (design: Setup assistant in the Game Master): a second global category "Quartermaster setup" in
//! the vanilla game settings. The page opens with the current state (the camouflage set the roles use, the base kit
//! radio); answers that differ from it are staged in QM_SetupDraft on the server, and the vanilla "Save and close"
//! writes roles.json (old file as roles.json.bak) and reloads roles, rules and loadouts at runtime, not
//! quartermaster.json (Ben, 10 December 2026: the former "Apply setup" row was easy to miss and its reload dropped live
//! settings).
//! Who sees it: gm.settingsAccess, as the settings page (QM_SettingsEditorAttributes.MayEdit).
class QM_SetupEditorAttributes
{
	static const ResourceName CONFIG = "{2EC1B26FB9FCE98E}Configs/Editor/QM_SetupAttributes.conf";
	static const ResourceName CATEGORY = "{68E2272CF214BCAB}Configs/Editor/AttributeCategories/QM_Setup.conf";

	static const string KEY_ROLES = "roles";
	static const string KEY_CAMO = "camo";
	static const string KEY_RADIO = "radio";

	//! Radio answer: no radio from the setup, every soldier keeps the one he spawns with
	static const string RADIO_OWN = "own";
	//! Vanilla dropdown of the editor attributes (SCR_DropdownEditorAttributeUIComponent, combobox "Combobox")
	static const ResourceName LAYOUT_DROPDOWN = "{2ECAE6EA5F6855C9}UI/layouts/Editor/Attributes/AttributePrefabs/AttributePrefab_Dropdown.layout";

	static const string ROLES_KEEP = "keep";
	static const string ROLES_DEFAULT = "default";

	//! Folders with soldiers of at least this many role labels count as a camouflage set
	protected static const int MIN_ROLES_PER_SET = 3;

	//! Separates the faction key from the folder in a camouflage value of another faction ("BWAR|Prefabs/…/Tropen/")
	static const string SET_SEPARATOR = "|";

	//------------------------------------------------------------------------------------------------
	//! The factions with a camouflage choice (at least two sets, their own and those of every other faction of the
	//! modset), in faction manager order; camouflage entry n belongs to the n-th of them. Not only playable ones: the
	//! attribute list is built once when the editor starts, and a Game Master scenario makes factions playable later.
	//! Catalogs do not change at runtime, so server and clients get the same list.
	static int GetCamoFactions(notnull array<SCR_Faction> outFactions)
	{
		outFactions.Clear();
		array<Faction> all = {};
		QM_LockerEditorAttributes.GetFactions(all);
		array<string> values = {};
		array<string> names = {};
		foreach (Faction faction : all)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (scrFaction && GetCamoChoices(scrFaction, values, names) >= 2)
				outFactions.Insert(scrFaction);
		}

		return outFactions.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! The camouflage sets a faction can choose (design: "Faction picker for styles"): its own sets first (value: the
	//! folder), then the sets of every other faction of the modset, also those not in the mission (value:
	//! "<faction key>|<folder>", name "<faction key>: <set>"). Order: own, the mission's factions in faction manager
	//! order, then the editor faction manager's factions sorted by key (QM_FactionCatalogs), so server and clients
	//! number them alike. A soldier of another faction gets the slot's faction at spawn (SCR_FactionPlayerLoadout,
	//! SCR_PlayerFactionLoadout.c:20-27, QM_RoleSlotLoadout sets it to the role's faction).
	static int GetCamoChoices(SCR_Faction faction, notnull array<string> outValues, notnull array<string> outNames)
	{
		outValues.Clear();
		outNames.Clear();
		if (!faction)
			return 0;

		string ownKey = faction.GetFactionKey();
		array<string> folders = {};
		GetSetsOf(ownKey, folders);
		foreach (string folder : folders)
		{
			outValues.Insert(folder);
			outNames.Insert(SetName(folder, folders));
		}

		array<string> keys = {};
		array<Faction> missionFactions = {};
		QM_LockerEditorAttributes.GetFactions(missionFactions);
		foreach (Faction missionFaction : missionFactions)
			keys.Insert(missionFaction.GetFactionKey());

		array<string> editorKeys = {};
		QM_FactionCatalogs.GetEditorFactionKeys(editorKeys);
		foreach (string editorKey : editorKeys)
		{
			if (!keys.Contains(editorKey))
				keys.Insert(editorKey);
		}

		foreach (string key : keys)
		{
			if (key == ownKey)
				continue;

			GetSetsOf(key, folders);
			foreach (string otherFolder : folders)
			{
				outValues.Insert(key + SET_SEPARATOR + otherFolder);
				outNames.Insert(key + ": " + SetName(otherFolder, folders));
			}
		}

		return outValues.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! "BWAR|folder" -> BWAR and folder; a plain folder is the own faction's
	static void ParseSet(string value, string ownKey, out string sourceKey, out string folder)
	{
		int separator = value.IndexOf(SET_SEPARATOR);
		if (separator < 0)
		{
			sourceKey = ownKey;
			folder = value;
			return;
		}

		sourceKey = value.Substring(0, separator);
		folder = QM_Str.Tail(value, separator + 1);
	}

	//------------------------------------------------------------------------------------------------
	static SCR_Faction GetCamoFaction(int index)
	{
		array<SCR_Faction> factions = {};
		GetCamoFactions(factions);
		if (index < 0 || index >= factions.Count())
			return null;

		return factions[index];
	}

	//------------------------------------------------------------------------------------------------
	//! Every hand radio in the arsenal catalogs of the loaded mods (QM_ItemDatabase, category radio), radio
	//! backpacks left out (they are clothing). Only catalogued items and sorted by path, so server and clients
	//! build the same list from the same mods.
	static int GetRadios(notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Clear();
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		array<string> paths = {};
		foreach (QM_ItemInfo info : items)
		{
			if (info.m_bCatalogued && info.m_sCategory == QM_ItemCategory.RADIO && IsHandRadio(info.m_sPrefab))
				paths.Insert(info.m_sPrefab);
		}

		paths.Sort();
		foreach (string path : paths)
		{
			outPrefabs.Insert(path);
		}

		return outPrefabs.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! A radio gadget the player carries (SCR_RadioComponent), not a radio backpack (clothing) and not a
	//! deployable radio such as the FIA radio tent (found in the self-test, it has a radio but no gadget)
	protected static bool IsHandRadio(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return false;

		IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
		if (!source || SCR_BaseContainerTools.FindComponentSource(source, BaseLoadoutClothComponent))
			return false;

		return SCR_BaseContainerTools.FindComponentSource(source, SCR_RadioComponent) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Dropdown text of a radio: its inventory name, with the file name when two radios share it
	static string RadioName(ResourceName prefab, notnull array<ResourceName> allRadios)
	{
		string name = QM_ArsenalFilter.DisplayNameOf(prefab);
		if (name.StartsWith("#"))
			name = WidgetManager.Translate(name);

		foreach (ResourceName other : allRadios)
		{
			if (other == prefab)
				continue;

			string otherName = QM_ArsenalFilter.DisplayNameOf(other);
			if (otherName.StartsWith("#"))
				otherName = WidgetManager.Translate(otherName);

			if (otherName == name)
				return string.Format("%1 (%2)", name, FilePath.StripExtension(FilePath.StripPath(prefab)));
		}

		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! Labels of the default roles (QM_RoleStore.FillDefaultCatalog). A local list, no static table.
	protected static void GetRoleLabels(notnull array<string> outLabels)
	{
		outLabels.Copy({"ROLE_LEADER", "ROLE_SCOUT", "ROLE_RIFLEMAN", "ROLE_MACHINEGUNNER", "ROLE_GRENADIER", "ROLE_MEDIC", "ROLE_RADIOOPERATOR", "ROLE_SAPPER", "ROLE_ANTITANK", "ROLE_SHARPSHOOTER"});
	}

	//------------------------------------------------------------------------------------------------
	//! Camouflage sets of a faction: the folders of its character catalog (EEntityCatalogType.CHARACTER) that hold
	//! soldiers of at least MIN_ROLES_PER_SET role labels. Mods keep each pattern in its own folder, for example
	//! Bundeswehr/ and Bundeswehr/Tropen/ (3FT), RHS_USAF_USMC_MEF/ and RHS_USAF_USMC_MEF_D/ (desert), or
	//! MSV/VKPO_Summer/ and MSV/Flora/. Sorted, so server and clients number them alike.
	static int GetSetsOf(string factionKey, notnull array<string> outFolders)
	{
		outFolders.Clear();
		SCR_EntityCatalog catalog = QM_FactionCatalogs.GetCatalog(factionKey, EEntityCatalogType.CHARACTER);
		if (!catalog)
			return 0;

		array<string> labelNames = {};
		GetRoleLabels(labelNames);
		map<string, int> coverage = new map<string, int>();
		array<SCR_EntityCatalogEntry> entries = {};
		foreach (string labelName : labelNames)
		{
			int label = typename.StringToEnum(EEditableEntityLabel, labelName);
			entries.Clear();
			// SCR_EntityCatalog.c:279
			if (catalog.GetEntityListWithLabel(label, entries) == 0)
				continue;

			set<string> seen = new set<string>();
			foreach (SCR_EntityCatalogEntry entry : entries)
			{
				string folder = FolderOf(entry.GetPrefab());
				if (folder.IsEmpty() || seen.Contains(folder))
					continue;

				seen.Insert(folder);
				coverage.Set(folder, coverage.Get(folder) + 1);
			}
		}

		foreach (string folder, int count : coverage)
		{
			if (count >= MIN_ROLES_PER_SET)
				outFolders.Insert(folder);
		}

		outFolders.Sort();
		return outFolders.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! The camouflage set the faction's roles use now (a value of GetCamoChoices): the set folder that holds the
	//! soldiers of most of its roles, if that is at least half of them; empty if the roles are mixed or use no set
	//! (the page then shows Keep)
	static string CurrentCamo(SCR_Faction faction)
	{
		if (!faction)
			return string.Empty;

		array<string> values = {};
		array<string> names = {};
		if (GetCamoChoices(faction, values, names) == 0)
			return string.Empty;

		// Folder -> value; the own faction's set wins if two factions share a folder
		string factionKey = faction.GetFactionKey();
		map<string, string> valueOfFolder = new map<string, string>();
		foreach (string value : values)
		{
			string sourceKey, folder;
			ParseSet(value, factionKey, sourceKey, folder);
			if (!valueOfFolder.Contains(folder))
				valueOfFolder.Set(folder, value);
		}

		map<string, int> counts = new map<string, int>();
		int roles;
		foreach (QM_Role role : QM_RoleStore.Get().GetRoles())
		{
			if (role.m_sFaction != factionKey && role.m_sFaction != QM_RoleStore.ANY_FACTION)
				continue;

			ResourceName prefab = role.GetCharacterPrefab(factionKey);
			if (prefab.IsEmpty())
				continue;

			roles++;
			string roleFolder = FolderOf(prefab);
			if (valueOfFolder.Contains(roleFolder))
				counts.Set(roleFolder, counts.Get(roleFolder) + 1);
		}

		string best;
		int bestCount;
		foreach (string countedFolder, int count : counts)
		{
			if (count > bestCount)
			{
				best = countedFolder;
				bestCount = count;
			}
		}

		if (bestCount == 0 || bestCount * 2 < roles)
			return string.Empty;

		return valueOfFolder.Get(best);
	}

	//------------------------------------------------------------------------------------------------
	//! The radio every role gets now: the base kit radio, RADIO_OWN if there is none
	static string CurrentRadio()
	{
		ResourceName radio = QM_RoleStore.Get().GetBaseKitRadio();
		if (radio.IsEmpty())
			return RADIO_OWN;

		return radio;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the folder of a prefab without the GUID, ending with /
	static string FolderOf(ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return string.Empty;

		return FilePath.StripFileName(prefab.GetPath());
	}

	//------------------------------------------------------------------------------------------------
	//! Button text of a set: its last folder name, or the last two if another set ends alike
	static string SetName(string folder, notnull array<string> allFolders)
	{
		string name = LastSegments(folder, 1);
		foreach (string other : allFolders)
		{
			if (other != folder && LastSegments(other, 1) == name)
				return LastSegments(folder, 2);
		}

		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected static string LastSegments(string folder, int count)
	{
		array<string> parts = {};
		folder.Split("/", parts, true);
		string result;
		for (int i = Math.Max(0, parts.Count() - count); i < parts.Count(); i++)
		{
			if (!result.IsEmpty())
				result += "/";

			result += parts[i];
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! The current soldier's counterpart in another set: the soldier of that folder whose file name shares the most
	//! name parts, fewest extra parts on a tie. BWAR_Character_TL_3FT.et -> BWAR_Character_TL.et,
	//! Character_RHS_USAF_USMC_SL.et -> Character_RHS_USAF_USMC_D_SL.et. Kept first, so the SL stays the SL
	//! even where the role label would find the officer, and roles whose label the catalog lacks (crew, pilot)
	//! change as well. \return empty if no soldier of the folder shares a part beyond the common ones
	static ResourceName FindCounterpart(string sourceKey, string folder, ResourceName current)
	{
		if (current.IsEmpty())
			return ResourceName.Empty;

		SCR_EntityCatalog catalog = QM_FactionCatalogs.GetCatalog(sourceKey, EEntityCatalogType.CHARACTER);
		if (!catalog)
			return ResourceName.Empty;

		array<string> currentParts = {};
		NameParts(current, currentParts);

		array<SCR_EntityCatalogEntry> entries = {};
		// SCR_EntityCatalog.c:211
		catalog.GetEntityList(entries);
		ResourceName best;
		int bestShared = -1;
		int bestExtra;
		int commonShared = int.MAX;
		array<string> parts = {};
		foreach (SCR_EntityCatalogEntry entry : entries)
		{
			ResourceName prefab = entry.GetPrefab();
			if (FolderOf(prefab) != folder)
				continue;

			NameParts(prefab, parts);
			int shared;
			foreach (string part : parts)
			{
				if (currentParts.Contains(part))
					shared++;
			}

			int extra = parts.Count() - shared;
			commonShared = Math.Min(commonShared, shared);
			if (shared > bestShared || (shared == bestShared && extra < bestExtra))
			{
				best = prefab;
				bestShared = shared;
				bestExtra = extra;
			}
		}

		// Only the parts every soldier of the folder shares (BWAR, Character) do not identify the role
		if (bestShared <= commonShared)
			return ResourceName.Empty;

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected static void NameParts(ResourceName prefab, notnull array<string> outParts)
	{
		outParts.Clear();
		string name = FilePath.StripExtension(FilePath.StripPath(prefab.GetPath()));
		name.ToLower();
		name.Split("_", outParts, true);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the faction's soldier with the role label in that folder, else empty
	static ResourceName FindSoldier(string sourceKey, string folder, string labelName)
	{
		if (labelName.IsEmpty())
			return ResourceName.Empty;

		int label = typename.StringToEnum(EEditableEntityLabel, labelName);
		if (typename.EnumToString(EEditableEntityLabel, label) != labelName)
			return ResourceName.Empty;

		SCR_EntityCatalog catalog = QM_FactionCatalogs.GetCatalog(sourceKey, EEntityCatalogType.CHARACTER);
		if (!catalog)
			return ResourceName.Empty;

		array<SCR_EntityCatalogEntry> entries = {};
		catalog.GetEntityListWithLabel(label, entries);
		foreach (SCR_EntityCatalogEntry entry : entries)
		{
			if (FolderOf(entry.GetPrefab()) == folder)
				return entry.GetPrefab();
		}

		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	static SCR_EditorAttributeList LoadList()
	{
		Resource container = BaseContainerTools.LoadContainer(CONFIG);
		if (!container || !container.IsValid())
		{
			QM_Log.Warn("Config", "QM_Settings_AttributesMissing", "cannot load " + CONFIG);
			return null;
		}

		SCR_EditorAttributeList list = SCR_EditorAttributeList.Cast(BaseContainerTools.CreateInstanceFromContainer(container.GetResource().ToBaseContainer()));
		if (!list)
			return null;

		// Which camouflage sets the server found, so admins see why a faction offers no choice
		if (QM_Authority.IsAuthority())
		{
			string summary;
			array<SCR_Faction> factions = {};
			GetCamoFactions(factions);
			array<string> values = {};
			array<string> names = {};
			foreach (SCR_Faction faction : factions)
			{
				GetCamoChoices(faction, values, names);
				array<string> ownFolders = {};
				GetSetsOf(faction.GetFactionKey(), ownFolders);
				summary += " " + faction.GetFactionKey() + " (playable " + faction.IsPlayable().ToString() + ", " + ownFolders.Count().ToString() + " own of " + values.Count().ToString() + " sets):";
				foreach (string folder : ownFolders)
					summary += " " + SetName(folder, ownFolders);
			}

			QM_Log.Info("Config", "QM_Setup_CamoSets", "factions with a camouflage choice:" + summary);

			array<ResourceName> radios = {};
			GetRadios(radios);
			string radioNames;
			foreach (ResourceName radio : radios)
			{
				radioNames += " " + FilePath.StripExtension(FilePath.StripPath(radio));
			}

			QM_Log.Info("Config", "QM_Setup_Radios", string.Format("%1 hand radios for the setup page:%2", radios.Count(), radioNames));
		}

		for (int i = 0, count = list.GetAttributesCount(); i < count; i++)
		{
			QM_SetupChoiceEditorAttribute choice = QM_SetupChoiceEditorAttribute.Cast(list.GetAttribute(i));
			if (choice)
				choice.QM_Setup();
		}

		return list;
	}
}

//! The staged answers of the setup page (server). Reset after "Apply setup" and after a reload of the files.
class QM_SetupDraft
{
	protected static ref QM_SetupDraft s_Instance;

	string m_sRoles = QM_SetupEditorAttributes.ROLES_KEEP;

	//! Faction key -> folder of the chosen camouflage set; a faction without entry keeps its soldiers
	ref map<string, string> m_mCamo = new map<string, string>();

	//! Empty: keep the current baseKitItems radio; RADIO_OWN: none; otherwise the radio prefab for every role
	string m_sRadio;

	//------------------------------------------------------------------------------------------------
	static QM_SetupDraft Get()
	{
		if (!s_Instance)
			s_Instance = new QM_SetupDraft();

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	static void Reset()
	{
		s_Instance = null;
	}

	//------------------------------------------------------------------------------------------------
	bool HasChanges()
	{
		return m_sRoles != QM_SetupEditorAttributes.ROLES_KEEP || !m_mCamo.IsEmpty() || !m_sRadio.IsEmpty();
	}
}

//! Builds the configuration from the draft (server)
class QM_SetupBuilder
{
	//------------------------------------------------------------------------------------------------
	//! Server: one Apply_S shortly after a confirmation of the page (the dialog writes every attribute one after the
	//! other)
	static void ScheduleApply_S(int playerId)
	{
		GetGame().GetCallqueue().Remove(Apply_S);
		GetGame().GetCallqueue().CallLater(Apply_S, 300, false, playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Called a moment after the Game Master confirmed the page, so every answer of that confirmation is staged.
	//! Nothing staged (only the settings page changed, or the answers match the current state): nothing happens.
	static void Apply_S(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!QM_Config.Get().MayUseSettings(playerId))
			return;

		QM_SetupDraft draft = QM_SetupDraft.Get();
		if (!draft.HasChanges())
			return;

		QM_RoleStore store;
		if (draft.m_sRoles == QM_SetupEditorAttributes.ROLES_DEFAULT)
			store = QM_RoleStore.CreateDefault();
		else
			store = QM_RoleStore.LoadCopy();

		if (!store)
		{
			QM_Log.Error("Config", "QM_Setup_Failed", "roles.json is not valid, the setup was not applied");
			if (controller)
				controller.QM_Notify("QM_Setup_FailedNotice");

			return;
		}

		string camoSummary;
		int recapture;
		foreach (string factionKey, string camoValue : draft.m_mCamo)
		{
			string sourceKey, folder;
			QM_SetupEditorAttributes.ParseSet(camoValue, factionKey, sourceKey, folder);
			SCR_Faction faction = SCR_Faction.Cast(GetGame().GetFactionManager().GetFactionByKey(factionKey));
			if (!faction)
				continue;

			int changed;
			string missing;
			set<string> newPrefabs = new set<string>();
			foreach (QM_Role role : store.GetRoles())
			{
				if (role.m_sFaction != factionKey && role.m_sFaction != QM_RoleStore.ANY_FACTION)
					continue;

				ResourceName soldier = QM_SetupEditorAttributes.FindCounterpart(sourceKey, folder, role.GetCharacterPrefab(factionKey));
				if (soldier.IsEmpty())
					soldier = QM_SetupEditorAttributes.FindSoldier(sourceKey, folder, role.m_sIconLabel);

				if (soldier.IsEmpty())
				{
					missing += " " + role.m_sId;
					continue;
				}

				if (role.m_sFaction == factionKey)
					role.m_sCharacterPrefab = soldier;
				else
					role.m_mFactionPrefabs.Set(factionKey, soldier);

				newPrefabs.Insert(soldier);
				changed++;

				// A base kit was captured on another soldier: its storage IDs do not fit the new one
				QM_BaseKitEntry kit = role.FindBaseKit(factionKey);
				if (kit && kit.m_sFaction == factionKey && kit.m_sCharacterPrefab != soldier)
					recapture++;
			}

			array<QM_Loadout> loadouts = {};
			QM_LoadoutStore.Get().GetForFaction(factionKey, int.MAX, loadouts, true);
			foreach (QM_Loadout loadout : loadouts)
			{
				if (!loadout.m_sCharacterPrefab.IsEmpty() && !newPrefabs.Contains(loadout.m_sCharacterPrefab))
					recapture++;
			}

			camoSummary += string.Format(" %1=%2 (%3 roles, without soldier:%4)", factionKey, camoValue, changed, missing);
		}

		string radioSummary = "kept";
		if (!draft.m_sRadio.IsEmpty())
		{
			ResourceName radio;
			if (draft.m_sRadio != QM_SetupEditorAttributes.RADIO_OWN)
				radio = draft.m_sRadio;

			store.SetBaseKitRadio(radio);
			radioSummary = draft.m_sRadio;
		}

		if (!store.SaveWithBackup())
		{
			QM_Log.Error("Config", "QM_Setup_Failed", string.Format("player %1 applied the setup, but roles.json could not be written", playerId));
			if (controller)
				controller.QM_Notify("QM_Setup_FailedNotice");

			return;
		}

		QM_Log.Info("Config", "QM_Setup_Applied", string.Format("player %1 (%2) applied the setup: roles=%3, camouflage:%4, radio %5; loadouts and base kits to capture again: %6 (previous file: roles.json.bak)",
			playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), draft.m_sRoles, camoSummary, radioSummary, recapture));

		QM_SetupDraft.Reset();
		string refused;
		QM_ConfigReload.ReloadAll_S(playerId, refused, false);
		if (controller)
			controller.QM_Notify("QM_Setup_AppliedNotice", recapture.ToString());
	}
}

//! One question of the setup page: the role catalog, the camouflage of one faction or the radio
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_SetupChoiceEditorAttribute : SCR_BasePresetsEditorAttribute
{
	[Attribute(desc: "roles, camo or radio")]
	protected string m_sQM_Key;

	[Attribute("0", desc: "camo: index of the playable faction")]
	protected int m_iQM_Faction;

	//------------------------------------------------------------------------------------------------
	//! Global attributes may be listed more than once per class (SCR_BaseEditorAttribute.c:101-107)
	override bool BoolAllowDuplicate()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		if (!m_UIInfo)
		{
			string text = "#QM_Setup_" + m_sQM_Key;
			LocalizedString name = text + "_Name";
			SCR_Faction faction;
			if (m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO)
				faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);

			// The camouflage question carries the faction's name (Faction.c:20)
			if (faction)
				name = QM_Text.FactionLabel(faction.GetFactionKey());

			m_UIInfo = QM_EditorAttributeUIInfo.Create(name, text + "_Description");
		}

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SetupEditorAttributes.CATEGORY;

		if (m_Layout.IsEmpty() && m_sQM_Key == QM_SetupEditorAttributes.KEY_RADIO)
			m_Layout = QM_SetupEditorAttributes.LAYOUT_DROPDOWN;
		else if (m_Layout.IsEmpty())
			m_Layout = QM_LockerEditorAttributes.LAYOUT_SELECTION;

		m_bUseIcon = false;
		array<string> values = {};
		array<string> names = {};
		GetChoices(values, names);
		m_iButtonsOnRow = Math.ClampInt(values.Count(), 1, 4);
	}

	//------------------------------------------------------------------------------------------------
	//! Values (what the draft stores) and button texts, in button order
	protected void GetChoices(notnull array<string> outValues, notnull array<string> outNames)
	{
		outValues.Clear();
		outNames.Clear();
		switch (m_sQM_Key)
		{
			case QM_SetupEditorAttributes.KEY_ROLES:
			{
				outValues.Copy({QM_SetupEditorAttributes.ROLES_KEEP, QM_SetupEditorAttributes.ROLES_DEFAULT});
				outNames.Copy({"#QM_Setup_roles_keep", "#QM_Setup_roles_default"});
				break;
			}
			case QM_SetupEditorAttributes.KEY_RADIO:
			{
				// No Keep: the page shows the radio that applies now
				outValues.Copy({QM_SetupEditorAttributes.RADIO_OWN});
				outNames.Copy({"#QM_Setup_radio_own"});
				array<ResourceName> radios = {};
				QM_SetupEditorAttributes.GetRadios(radios);
				foreach (ResourceName radio : radios)
				{
					outValues.Insert(radio);
					outNames.Insert(QM_SetupEditorAttributes.RadioName(radio, radios));
				}

				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				outValues.Insert(string.Empty);
				outNames.Insert("#QM_Setup_camo_keep");
				array<string> setValues = {};
				array<string> setNames = {};
				QM_SetupEditorAttributes.GetCamoChoices(QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction), setValues, setNames);
				foreach (int i, string setValue : setValues)
				{
					outValues.Insert(setValue);
					outNames.Insert(setNames[i]);
				}

				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, "setup." + m_sQM_Key))
			return null;

		array<string> values = {};
		array<string> names = {};
		GetChoices(values, names);
		QM_SetupDraft draft = QM_SetupDraft.Get();
		switch (m_sQM_Key)
		{
			case QM_SetupEditorAttributes.KEY_ROLES:
				return SCR_BaseEditorAttributeVar.CreateInt(Math.Max(0, values.Find(draft.m_sRoles)));

			case QM_SetupEditorAttributes.KEY_RADIO:
			{
				if (values.Count() < 2)
					return null;

				// The staged answer, else the radio that applies now
				string radio = draft.m_sRadio;
				if (radio.IsEmpty())
					radio = QM_SetupEditorAttributes.CurrentRadio();

				return SCR_BaseEditorAttributeVar.CreateInt(Math.Max(0, values.Find(radio)));
			}

			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				// Shown once the faction is playable (SCR_Faction.c:342): the server reads the attributes each time
				// the page opens, so a faction a Game Master makes playable gets its row then
				SCR_Faction faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!faction || !faction.IsPlayable() || values.Count() < 3)
					return null;

				// The staged answer, else the set the roles use now (Keep if they are mixed)
				string folder;
				if (!draft.m_mCamo.Find(faction.GetFactionKey(), folder))
					folder = QM_SetupEditorAttributes.CurrentCamo(faction);

				return SCR_BaseEditorAttributeVar.CreateInt(Math.Max(0, values.Find(folder)));
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		if (!var || !IsGameMode(item) || !QM_SettingsEditorAttributes.MayEdit(manager, "setup." + m_sQM_Key))
			return;

		array<string> values = {};
		array<string> names = {};
		GetChoices(values, names);
		int index = var.GetInt();
		if (!values.IsIndexValid(index))
			return;

		QM_SetupDraft draft = QM_SetupDraft.Get();
		switch (m_sQM_Key)
		{
			case QM_SetupEditorAttributes.KEY_ROLES:
			{
				draft.m_sRoles = values[index];
				break;
			}
			case QM_SetupEditorAttributes.KEY_RADIO:
			{
				// The radio that applies now is no change
				if (values[index] == QM_SetupEditorAttributes.CurrentRadio())
				{
					draft.m_sRadio = string.Empty;
					return;
				}

				draft.m_sRadio = values[index];
				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				SCR_Faction faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!faction)
					return;

				// Keep or the set the roles use now is no change
				if (values[index].IsEmpty() || values[index] == QM_SetupEditorAttributes.CurrentCamo(faction))
				{
					draft.m_mCamo.Remove(faction.GetFactionKey());
					return;
				}

				draft.m_mCamo.Set(faction.GetFactionKey(), values[index]);
				break;
			}
		}

		// Keep roles is no change either
		if (m_sQM_Key == QM_SetupEditorAttributes.KEY_ROLES && values[index] == QM_SetupEditorAttributes.ROLES_KEEP)
			return;

		QM_Log.Info("Config", "QM_Setup_Staged", string.Format("player %1 (%2) set setup %3 to '%4' (written with Save and close)", playerID, GetGame().GetPlayerManager().GetPlayerName(playerID), m_sQM_Key, values[index]));
		// After the other answers of the same confirmation are written
		QM_SetupBuilder.ScheduleApply_S(playerID);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();
		array<string> values = {};
		array<string> names = {};
		GetChoices(values, names);
		foreach (int i, string name : names)
		{
			SCR_EditorAttributeFloatStringValueHolder holder = new SCR_EditorAttributeFloatStringValueHolder();
			holder.SetName(name);
			holder.SetFloatValue(i);
			m_aValues.Insert(holder);
		}
	}
}
