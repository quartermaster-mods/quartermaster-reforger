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
	static const string KEY_CAMO_FACTION = "camoFaction";
	static const string KEY_CAMO_OVERRIDE = "camoOverride";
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
	//! The factions whose uniforms a faction may wear (two-step uniform choice, Ben, 11 December 2026): itself first,
	//! then every other faction of the modset with at least one set, in the order of GetCamoChoices
	static int GetCamoSources(SCR_Faction faction, notnull array<string> outKeys)
	{
		outKeys.Clear();
		array<string> values = {};
		array<string> names = {};
		GetCamoChoices(faction, values, names);
		string ownKey = faction.GetFactionKey();
		foreach (string value : values)
		{
			string sourceKey, folder;
			ParseSet(value, ownKey, sourceKey, folder);
			if (!outKeys.Contains(sourceKey))
				outKeys.Insert(sourceKey);
		}

		return outKeys.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! The sets of one source faction as camo.sets values for the faction (own: "folder", other: "KEY|folder"), with
	//! their names
	static int GetCamoSets(string factionKey, string sourceKey, notnull array<string> outValues, notnull array<string> outNames)
	{
		outValues.Clear();
		outNames.Clear();
		array<string> folders = {};
		GetSetsOf(sourceKey, folders);
		foreach (string folder : folders)
		{
			if (sourceKey == factionKey)
				outValues.Insert(folder);
			else
				outValues.Insert(sourceKey + SET_SEPARATOR + folder);

			outNames.Insert(SetName(folder, folders));
		}

		return outValues.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! \return the first set of the source faction for the faction, else empty
	static string FirstSetValue(string factionKey, string sourceKey)
	{
		array<string> values = {};
		array<string> names = {};
		if (GetCamoSets(factionKey, sourceKey, values, names) == 0)
			return string.Empty;

		return values[0];
	}

	//------------------------------------------------------------------------------------------------
	//! The saved set of the faction: quartermaster.json on the server, the replicated table on clients
	static string SavedCamo(string factionKey)
	{
		if (QM_Authority.IsAuthority())
			return QM_Config.Get().GetCamoSet(factionKey);

		return QM_Camo.GetSet(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	static bool SavedCamoOverride()
	{
		if (QM_Authority.IsAuthority())
			return QM_Config.Get().m_bCamoOverride;

		return QM_Camo.IsOverride();
	}

	//------------------------------------------------------------------------------------------------
	//! \return the faction whose uniforms the faction wears now (the source of its saved set), else the faction itself
	static string SavedCamoSource(string factionKey)
	{
		string value = SavedCamo(factionKey);
		if (value.IsEmpty())
			return factionKey;

		string sourceKey, folder;
		ParseSet(value, factionKey, sourceKey, folder);
		return sourceKey;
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
	//! Dropdown texts of the radios, in the same order: each inventory name read once, with the file name when two
	//! radios share it
	static void RadioNames(notnull array<ResourceName> radios, notnull array<string> outNames)
	{
		outNames.Clear();
		map<string, int> counts = new map<string, int>();
		foreach (ResourceName radio : radios)
		{
			string name = QM_ArsenalFilter.DisplayNameOf(radio);
			if (name.StartsWith("#"))
				name = WidgetManager.Translate(name);

			outNames.Insert(name);
			counts.Set(name, counts.Get(name) + 1);
		}

		foreach (int i, ResourceName prefab : radios)
		{
			if (counts.Get(outNames[i]) > 1)
				outNames[i] = string.Format("%1 (%2)", outNames[i], FilePath.StripExtension(FilePath.StripPath(prefab)));
		}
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
		// Filled on first use like QM_FactionCatalogs (catalogs do not change at runtime): without it, every row of the
		// setup page read the sets of every faction again (about 130 ms per page open with the Fsch modset)
		if (!s_mSets)
			s_mSets = new map<string, ref array<string>>();

		array<string> cached;
		if (s_mSets.Find(factionKey, cached))
		{
			outFolders.Copy(cached);
			return outFolders.Count();
		}

		cached = {};
		s_mSets.Insert(factionKey, cached);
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
		cached.Copy(outFolders);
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

	//! Faction key -> its camouflage set folders (GetSetsOf), filled on first use
	protected static ref map<string, ref array<string>> s_mSets;

	//! The set and radio summary is logged once per server run (LoadList)
	protected static bool s_bSummaryLogged;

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

		// Which camouflage sets the server found, so admins see why a faction offers no choice. Once per server run:
		// it reads every faction's sets (about 140 ms with the Fsch modset), and the page is built at every opening.
		if (QM_Authority.IsAuthority() && !s_bSummaryLogged)
		{
			s_bSummaryLogged = true;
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

	//! Faction key -> chosen set value (camo.sets format, empty: none); only changed rows
	ref map<string, string> m_mCamo = new map<string, string>();

	//! Faction key -> key of the faction whose uniforms it gets now; its first set is saved (QM_SetupBuilder.Apply_S)
	ref map<string, string> m_mCamoFaction = new map<string, string>();

	//! camo.override: -1 unchanged, 0 off, 1 on
	int m_iCamoOverride = -1;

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
		return m_sRoles != QM_SetupEditorAttributes.ROLES_KEEP || !m_mCamo.IsEmpty() || !m_mCamoFaction.IsEmpty() || m_iCamoOverride >= 0 || !m_sRadio.IsEmpty();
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

		// Uniforms (Ben, 11 December 2026): camo.* in quartermaster.json, applied at spawn (QM_Camo); roles.json keeps
		// the roles' own soldiers, so switching the override off brings them back
		QM_Config config = QM_Config.Get();
		string camoSummary;
		bool camoChanged;
		if (draft.m_iCamoOverride >= 0)
		{
			config.m_bCamoOverride = draft.m_iCamoOverride == 1;
			camoSummary += " override=" + config.m_bCamoOverride.ToString();
			camoChanged = true;
		}

		array<string> camoKeys = {};
		foreach (string changedKey, string changedSource : draft.m_mCamoFaction)
			camoKeys.Insert(changedKey);

		foreach (string setKey, string setValue : draft.m_mCamo)
		{
			if (!camoKeys.Contains(setKey))
				camoKeys.Insert(setKey);
		}

		foreach (string factionKey : camoKeys)
		{
			// The set picked in the row below; a new uniform faction whose set row was left as filled gets its first
			// set (the dialog only sends rows whose value changed)
			string camoValue;
			string sourceKey;
			if (!draft.m_mCamo.Find(factionKey, camoValue) && draft.m_mCamoFaction.Find(factionKey, sourceKey))
				camoValue = QM_SetupEditorAttributes.FirstSetValue(factionKey, sourceKey);

			config.SetCamoSet(factionKey, camoValue);
			camoChanged = true;
			camoSummary += " " + factionKey + "=" + camoValue;
		}

		if (camoChanged && !config.SaveWithBackup())
		{
			QM_Log.Error("Config", "QM_Setup_Failed", string.Format("player %1 applied the setup, but quartermaster.json could not be written", playerId));
			if (controller)
				controller.QM_Notify("QM_Setup_FailedNotice");

			return;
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

		bool rolesChanged = draft.m_sRoles != QM_SetupEditorAttributes.ROLES_KEEP || !draft.m_sRadio.IsEmpty();
		if (rolesChanged && !store.SaveWithBackup())
		{
			QM_Log.Error("Config", "QM_Setup_Failed", string.Format("player %1 applied the setup, but roles.json could not be written", playerId));
			if (controller)
				controller.QM_Notify("QM_Setup_FailedNotice");

			return;
		}

		QM_Log.Info("Config", "QM_Setup_Applied", string.Format("player %1 (%2) applied the setup: roles=%3, uniforms:%4, radio %5 (previous files: roles.json.bak, quartermaster.json.bak)",
			playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), draft.m_sRoles, camoSummary, radioSummary));

		QM_SetupDraft.Reset();

		// Only roles.json changed on disk, and only if roles or radio changed. Uniforms live in the config in memory:
		// applying is enough, and no reload resends the extra items to every client (QM_SetExtraItems_S).
		if (rolesChanged)
		{
			string refused;
			QM_ConfigReload.ReloadAll_S(playerId, refused, false);
		}
		else
		{
			QM_ConfigReload.ApplyAll_S();
		}

		if (controller)
			controller.QM_Notify("QM_Setup_AppliedNotice");
	}
}

//! One question of the setup page: the role catalog, the camouflage of one faction or the radio
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_SetupChoiceEditorAttribute : SCR_BasePresetsEditorAttribute
{
	[Attribute(desc: "roles, camoOverride, camoFaction, camo or radio")]
	protected string m_sQM_Key;

	[Attribute("0", desc: "camoFaction, camo: index of the faction (GetCamoFactions)")]
	protected int m_iQM_Faction;

	//! camoOverride row: its current value on the open page (greys out the uniform rows)
	protected int m_iQM_CurrentIndex = -1;

	//! camo row: the uniform faction picked in the row above while the page is open, empty: the saved one
	protected string m_sQM_ShownSource;

	//! camo row: the set list changed while the page is open (names, selected index); the dropdown rebuilds itself
	//! (QM_DropdownEditorAttributeUI.c)
	protected ref ScriptInvoker m_QM_OnEntriesChanged;

	//------------------------------------------------------------------------------------------------
	string QM_GetKey()
	{
		return m_sQM_Key;
	}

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
			if (IsCamoRow())
				faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);

			// "Uniform faction (US)", "Uniform set (US)"
			if (faction)
				name = QM_Text.Get("QM_Setup_" + m_sQM_Key + "_Name", faction.GetFactionKey());

			m_UIInfo = QM_EditorAttributeUIInfo.Create(name, text + "_Description");
		}

		// The radio sits under the base kit items, on the loadouts page (Ben, 19 December 2026; loadouts page since 18 December); it is still staged
		// and applied by QM_SetupBuilder, which writes roles.json
		if (m_CategoryConfig.IsEmpty() && m_sQM_Key == QM_SetupEditorAttributes.KEY_RADIO)
			m_CategoryConfig = QM_SettingsEditorAttributes.CategoryFor("radio");
		else if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_SetupEditorAttributes.CATEGORY;

		// Dropdowns: a long list of sets overflowed as buttons (Ben, 11 December 2026)
		if (m_Layout.IsEmpty() && (m_sQM_Key == QM_SetupEditorAttributes.KEY_RADIO || IsCamoRow()))
			m_Layout = QM_SetupEditorAttributes.LAYOUT_DROPDOWN;
		else if (m_Layout.IsEmpty())
			m_Layout = QM_LockerEditorAttributes.LAYOUT_SELECTION;

		m_bUseIcon = false;
		// Buttons per row only matter for button rows; a dropdown's choices are built when the page shows them
		// (the radio list read every radio's name 17 x 17 times here, 290 ms per page open with the Fsch modset)
		if (m_Layout == QM_SetupEditorAttributes.LAYOUT_DROPDOWN)
			return;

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
				array<string> radioNames = {};
				QM_SetupEditorAttributes.RadioNames(radios, radioNames);
				foreach (int r, ResourceName radio : radios)
				{
					outValues.Insert(radio);
					outNames.Insert(radioNames[r]);
				}

				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO_OVERRIDE:
			{
				outValues.Copy({"0", "1"});
				outNames.Copy({"#QM_Setup_camoOverride_off", "#QM_Setup_camoOverride_on"});
				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO_FACTION:
			{
				// Itself first, then every faction with uniform sets
				SCR_Faction target = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!target)
					break;

				QM_SetupEditorAttributes.GetCamoSources(target, outValues);
				foreach (string sourceKey : outValues)
					outNames.Insert(QM_Text.FactionLabel(sourceKey));

				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				// Keep, then the sets of the faction saved in the row above (the list is built when the page opens)
				SCR_Faction owner = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!owner)
					break;

				string ownerKey = owner.GetFactionKey();
				array<string> setValues = {};
				array<string> setNames = {};
				QM_SetupEditorAttributes.GetCamoSets(ownerKey, ShownCamoSource(ownerKey), setValues, setNames);
				outValues.Insert(string.Empty);
				outNames.Insert("#QM_Setup_camo_keep");
				foreach (int i, string setValue : setValues)
				{
					outValues.Insert(setValue);
					outNames.Insert(setNames[i]);
				}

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

			case QM_SetupEditorAttributes.KEY_CAMO_OVERRIDE:
			{
				int overrideIndex = QM_SetupEditorAttributes.SavedCamoOverride();
				if (draft.m_iCamoOverride >= 0)
					overrideIndex = draft.m_iCamoOverride;

				return SCR_BaseEditorAttributeVar.CreateInt(overrideIndex);
			}

			case QM_SetupEditorAttributes.KEY_CAMO_FACTION:
			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				// Shown once the faction is playable (SCR_Faction.c:342): the server reads the attributes each time
				// the page opens, so a faction a Game Master makes playable gets its rows then
				SCR_Faction faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!faction || !faction.IsPlayable() || values.Count() < 2)
					return null;

				string factionKey = faction.GetFactionKey();
				string current;
				m_sQM_ShownSource = string.Empty;
				if (m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO_FACTION)
				{
					if (!draft.m_mCamoFaction.Find(factionKey, current))
						current = QM_SetupEditorAttributes.SavedCamoSource(factionKey);
				}
				else if (!draft.m_mCamo.Find(factionKey, current))
				{
					current = QM_SetupEditorAttributes.SavedCamo(factionKey);
				}

				return SCR_BaseEditorAttributeVar.CreateInt(Math.Max(0, values.Find(current)));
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
			case QM_SetupEditorAttributes.KEY_CAMO_OVERRIDE:
			{
				if ((index == 1) == QM_SetupEditorAttributes.SavedCamoOverride())
				{
					draft.m_iCamoOverride = -1;
					return;
				}

				draft.m_iCamoOverride = index;
				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO_FACTION:
			{
				SCR_Faction sourceOwner = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!sourceOwner)
					return;

				// The faction it wears now is no change
				if (values[index] == QM_SetupEditorAttributes.SavedCamoSource(sourceOwner.GetFactionKey()))
				{
					draft.m_mCamoFaction.Remove(sourceOwner.GetFactionKey());
					return;
				}

				draft.m_mCamoFaction.Set(sourceOwner.GetFactionKey(), values[index]);
				break;
			}
			case QM_SetupEditorAttributes.KEY_CAMO:
			{
				SCR_Faction faction = QM_SetupEditorAttributes.GetCamoFaction(m_iQM_Faction);
				if (!faction)
					return;

				// The saved set is no change
				if (values[index] == QM_SetupEditorAttributes.SavedCamo(faction.GetFactionKey()))
				{
					draft.m_mCamo.Remove(faction.GetFactionKey());
					return;
				}

				draft.m_mCamo.Set(faction.GetFactionKey(), values[index]);
				break;
			}		}

		// Keep roles is no change either
		if (m_sQM_Key == QM_SetupEditorAttributes.KEY_ROLES && values[index] == QM_SetupEditorAttributes.ROLES_KEEP)
			return;

		QM_Log.Info("Config", "QM_Setup_Staged", string.Format("player %1 (%2) set setup %3 to '%4' (written with Save and close)", playerID, GetGame().GetPlayerManager().GetPlayerName(playerID), m_sQM_Key, values[index]));
		// After the other answers of the same confirmation are written
		QM_SetupBuilder.ScheduleApply_S(playerID);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCamoRow()
	{
		return m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO || m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO_FACTION;
	}

	//------------------------------------------------------------------------------------------------
	//! The uniform faction the set row lists: the one picked above while the page is open, else (server) the staged
	//! one (the dialog writes the rows in list order, the faction row first), else the saved one
	protected string ShownCamoSource(string ownerKey)
	{
		if (!m_sQM_ShownSource.IsEmpty())
			return m_sQM_ShownSource;

		string staged;
		if (QM_Authority.IsAuthority() && QM_SetupDraft.Get().m_mCamoFaction.Find(ownerKey, staged))
			return staged;

		return QM_SetupEditorAttributes.SavedCamoSource(ownerKey);
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvoker QM_GetOnEntriesChanged()
	{
		if (!m_QM_OnEntriesChanged)
			m_QM_OnEntriesChanged = new ScriptInvoker();

		return m_QM_OnEntriesChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! The page opens: the set row lists the saved uniform faction again (the presets are built now,
	//! SCR_BasePresetsEditorAttribute.c:31-34)
	override int GetEntries(notnull array<ref SCR_BaseEditorAttributeEntry> outEntries)
	{
		if (m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO)
			m_sQM_ShownSource = string.Empty;

		return super.GetEntries(outEntries);
	}

	//------------------------------------------------------------------------------------------------
	//! "Override faction uniforms" off greys out the uniform rows. A new uniform faction fills the set row below with
	//! that faction's sets at once and selects the first (Ben, 11 December 2026).
	override void UpdateInterlinkedVariables(SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, bool isInit = false)
	{
		super.UpdateInterlinkedVariables(var, manager, isInit);
		if (!manager || !var || (m_sQM_Key != QM_SetupEditorAttributes.KEY_CAMO_OVERRIDE && m_sQM_Key != QM_SetupEditorAttributes.KEY_CAMO_FACTION))
			return;

		array<SCR_BaseEditorAttribute> rows = {};
		manager.GetActiveAttributesOfType(QM_SetupChoiceEditorAttribute, rows);
		if (m_sQM_Key == QM_SetupEditorAttributes.KEY_CAMO_FACTION)
		{
			if (!isInit)
				FillSetRow(rows, var.GetInt());

			return;
		}

		m_iQM_CurrentIndex = var.GetInt();
		foreach (SCR_BaseEditorAttribute each : rows)
		{
			QM_SetupChoiceEditorAttribute camoRow = QM_SetupChoiceEditorAttribute.Cast(each);
			// SCR_BaseEditorAttribute.c:172; SetAttributeEnabled only finds the first row of a class
			if (camoRow && camoRow.IsCamoRow())
				camoRow.Enable(m_iQM_CurrentIndex == 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Faction row: the set row of the same faction now lists the sets of the faction at index, the first selected
	protected void FillSetRow(notnull array<SCR_BaseEditorAttribute> rows, int index)
	{
		array<string> sources = {};
		array<string> sourceNames = {};
		GetChoices(sources, sourceNames);
		if (!sources.IsIndexValid(index))
			return;

		foreach (SCR_BaseEditorAttribute each : rows)
		{
			QM_SetupChoiceEditorAttribute setRow = QM_SetupChoiceEditorAttribute.Cast(each);
			if (!setRow || setRow.m_sQM_Key != QM_SetupEditorAttributes.KEY_CAMO || setRow.m_iQM_Faction != m_iQM_Faction)
				continue;

			setRow.m_sQM_ShownSource = sources[index];
			setRow.CreatePresets();
			array<string> values = {};
			array<string> names = {};
			setRow.GetChoices(values, names);

			// Keep is entry 0; the first set if there is one
			int selected = Math.Min(1, values.Count() - 1);
			SCR_BaseEditorAttributeVar setVar = setRow.GetVariable();
			if (setVar)
				setVar.SetInt(selected);

			setRow.QM_GetOnEntriesChanged().Invoke(names, selected);
		}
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
