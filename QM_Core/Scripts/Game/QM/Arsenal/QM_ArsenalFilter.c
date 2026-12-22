//! Category filter for arsenal crates on the client (design: Arsenal whitelist, category filter; M4). One key steps
//! through the groups (QM_ArsenalFilterNext: Ctrl+F, gamepad L3); a weapon group shows its weapons and the
//! magazines that fit them. The filter works with and without item rules and acts where hiding acts, before the
//! crate builds preview entities and slots (QM_ArsenalTiming.Filter). It resets each time the inventory opens.
//! The text search (M6, QM_ArsenalSearchBar) narrows further: only items whose name contains the text stay.
class QM_ArsenalFilter
{
	static const string ALL = "all";
	static const string ATTACHMENTS = "attachments";
	static const string CLOTHING = "clothing";
	static const string EQUIPMENT = "equipment";

	protected static string s_sGroup = ALL;
	//! Prefabs the open crates listed (after hiding) since the inventory opened; groups without any are skipped
	protected static ref set<ResourceName> s_Listed;
	//! Wells of the listed weapons of the active weapon group, for its magazines
	protected static ref set<string> s_GroupWells;
	//! Search text in lower case; empty: no text filter
	protected static string s_sSearch;
	//! Display names per prefab, read once on the client (DisplayNameOf)
	protected static ref map<ResourceName, string> s_mNames;

	//------------------------------------------------------------------------------------------------
	//! The steps in order; a local list, no static table (CLAUDE.md rule 3)
	static void GetGroups(notnull array<string> outGroups)
	{
		outGroups.Copy({ALL, QM_ItemCategory.RIFLE, QM_ItemCategory.MG, QM_ItemCategory.SNIPER, QM_ItemCategory.LAUNCHER,
			QM_ItemCategory.PISTOL, QM_ItemCategory.AMMO, QM_ItemCategory.GRENADE, QM_ItemCategory.MEDICAL, ATTACHMENTS, CLOTHING, EQUIPMENT});
	}

	//------------------------------------------------------------------------------------------------
	static void Reset()
	{
		s_sGroup = ALL;
		s_GroupWells = null;
		s_sSearch = string.Empty;
		s_Listed = new set<ResourceName>();
	}

	//------------------------------------------------------------------------------------------------
	//! Does the filter drop anything: a group other than All, or a search text?
	static bool IsActive()
	{
		return s_sGroup != ALL || !s_sSearch.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsGroupActive()
	{
		return s_sGroup != ALL;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the search text changed
	static bool SetSearch(string text)
	{
		text.TrimInPlace();
		text.ToLower();
		if (text == s_sSearch)
			return false;

		s_sSearch = text;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static string GetSearch()
	{
		return s_sSearch;
	}

	//------------------------------------------------------------------------------------------------
	//! Display name of an item in lower case, as the inventory shows it, translated into the game language.
	//! Read from the prefab: InventoryItemComponent > Attributes > ItemDisplayName > Name (for example
	//! Grenade_M67.et), the component found as SCR_ComponentHelper.GetInventoryItemComponentSource does
	//! (SCR_ComponentHelper.c:40). Items without a name are found by their file name.
	static string NameOf(ResourceName prefab)
	{
		string name = DisplayNameOf(prefab);
		name.ToLower();
		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! Display name as the inventory shows it (see NameOf), cached
	static string DisplayNameOf(ResourceName prefab)
	{
		if (!s_mNames)
			s_mNames = new map<ResourceName, string>();

		string name;
		if (s_mNames.Find(prefab, name))
			return name;

		name = ReadName(prefab);
		if (name.IsEmpty())
			name = FilePath.StripExtension(FilePath.StripPath(prefab));

		s_mNames.Set(prefab, name);
		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! True when the item has a name of its own; DisplayNameOf falls back to the file name
	static bool HasDisplayName(ResourceName prefab)
	{
		string name = DisplayNameOf(prefab);
		return name != FilePath.StripExtension(FilePath.StripPath(prefab)) && !ReadName(prefab).IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The filter group an item belongs to (GetGroups without All); unknown items count as equipment
	static string GroupOf(ResourceName prefab)
	{
		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		if (!info)
			return EQUIPMENT;

		string category = info.m_sCategory;
		if (category == QM_ItemCategory.OPTIC || category == QM_ItemCategory.BIPOD || category == QM_ItemCategory.ATTACHMENT)
			return ATTACHMENTS;

		if (category == QM_ItemCategory.UNIFORM || category == QM_ItemCategory.VEST || category == QM_ItemCategory.HELMET || category == QM_ItemCategory.BACKPACK)
			return CLOTHING;

		array<string> groups = {};
		GetGroups(groups);
		if (category != ALL && groups.Contains(category))
			return category;

		return EQUIPMENT;
	}

	//------------------------------------------------------------------------------------------------
	protected static string ReadName(ResourceName prefab)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return string.Empty;

		IEntitySource source = resource.GetResource().ToEntitySource();
		IEntityComponentSource item = SCR_ComponentHelper.GetInventoryItemComponentSource(source);
		if (!item)
			return string.Empty;

		BaseContainer attributes = item.GetObject("Attributes");
		if (!attributes)
			return string.Empty;

		BaseContainer display = attributes.GetObject("ItemDisplayName");
		if (!display)
			return string.Empty;

		string name;
		display.Get("Name", name);
		if (!name.IsEmpty() && name.Get(0) == "#")
			name = WidgetManager.Translate(name);

		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! A crate listed this prefab (called for every prefab that passed hiding)
	static void NoteListed(ResourceName prefab)
	{
		if (!s_Listed)
			s_Listed = new set<ResourceName>();

		s_Listed.Insert(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Steps to the next group that has an item in the open crates (the search text does not count)
	//! \return false if no crate listed anything since the inventory opened
	static bool Next()
	{
		if (!s_Listed || s_Listed.IsEmpty())
			return false;

		array<string> groups = {};
		GetGroups(groups);
		int current = groups.Find(s_sGroup);
		for (int step = 1; step <= groups.Count(); step++)
		{
			string candidate = groups[(current + step) % groups.Count()];
			if (candidate == ALL || HasAny(candidate))
			{
				Select(candidate);
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	static void Select(string group)
	{
		s_sGroup = group;
		s_GroupWells = null;
		if (!QM_ItemDatabase.IsFirearm(group))
			return;

		// Only weapons the crates list (after hiding): magazines of hidden weapons stay out, so a group whose
		// weapons are all hidden has nothing and is skipped
		s_GroupWells = new set<string>();
		if (!s_Listed)
			return;

		QM_ItemDatabase database = QM_ItemDatabase.Get();
		foreach (ResourceName prefab : s_Listed)
		{
			QM_ItemInfo item = database.FindOrClassify(prefab);
			if (!item || item.m_sCategory != group)
				continue;

			foreach (string well : item.m_aWells)
				s_GroupWells.Insert(well);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Has a group items in the open crates? The search text does not count, so the bar stays the same while typing
	static bool HasAny(string group)
	{
		return group == ALL || Count(group) > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! How many different items the group shows in the open crates, a weapon group with its magazines; the search
	//! text does not count
	static int Count(string group)
	{
		if (!s_Listed)
			return 0;

		string previous = s_sGroup;
		Select(group);
		int count;
		foreach (ResourceName prefab : s_Listed)
		{
			if (MatchesGroup(prefab))
				count++;
		}

		Select(previous);
		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Does the prefab stay: in the active group and, while there is a search text, named with it?
	static bool Matches(ResourceName prefab)
	{
		if (!MatchesGroup(prefab))
			return false;

		return s_sSearch.IsEmpty() || NameOf(prefab).Contains(s_sSearch);
	}

	//------------------------------------------------------------------------------------------------
	//! Does the prefab belong to the active group?
	protected static bool MatchesGroup(ResourceName prefab)
	{
		if (s_sGroup == ALL)
			return true;

		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		if (!info)
			return false;

		string category = info.m_sCategory;
		if (category == s_sGroup)
			return true;

		if (s_GroupWells && category == QM_ItemCategory.AMMO)
		{
			foreach (string well : info.m_aWells)
			{
				if (s_GroupWells.Contains(well))
					return true;
			}

			return false;
		}

		if (s_sGroup == ATTACHMENTS)
			return category == QM_ItemCategory.OPTIC || category == QM_ItemCategory.BIPOD || category == QM_ItemCategory.ATTACHMENT;

		if (s_sGroup == CLOTHING)
			return category == QM_ItemCategory.UNIFORM || category == QM_ItemCategory.VEST || category == QM_ItemCategory.HELMET || category == QM_ItemCategory.BACKPACK;

		if (s_sGroup == EQUIPMENT)
		{
			return category == QM_ItemCategory.EXPLOSIVE || category == QM_ItemCategory.RADIO
				|| category == QM_ItemCategory.TOOL || category == QM_ItemCategory.MISC;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Does a crate title carry more than the crate name (active filter, Game Master notice)?
	static bool HasLabelExtras()
	{
		return IsGroupActive() || QM_ClientRules.IsGameMasterExempt();
	}

	//------------------------------------------------------------------------------------------------
	//! Header text for a crate: "<crate name> · Filter: MG" while a group is active, followed by
	//! "· GM: Full QM Access" while crates would hide items but the player is Game Master
	static string Label(string crateName)
	{
		// QM_Text translates parameters that are string table keys (the crate name usually is one)
		string label = crateName;
		if (IsGroupActive())
		{
			string filter = QM_Text.Get("QM_Arsenal_Filter", QM_Text.Get("QM_Filter_" + s_sGroup));
			label = QM_Text.Get("QM_Arsenal_FilterTitle", label, filter);
		}

		if (QM_ClientRules.IsGameMasterExempt())
			label = QM_Text.Get("QM_Arsenal_FilterTitle", label, QM_Text.Get("QM_Arsenal_GameMaster"));

		return label;
	}

	//------------------------------------------------------------------------------------------------
	//! Navigation bar label: "Filter" while all items show, else "Filter: <group>"; "· GM: Full QM Access" follows
	//! while the player is Game Master and crates would hide items
	static string ButtonLabel()
	{
		string label = QM_Text.Get("QM_Arsenal_FilterButton");
		if (IsGroupActive())
			label = QM_Text.Get("QM_Arsenal_Filter", QM_Text.Get("QM_Filter_" + s_sGroup));

		if (QM_ClientRules.IsGameMasterExempt())
			label = QM_Text.Get("QM_Arsenal_FilterTitle", label, QM_Text.Get("QM_Arsenal_GameMaster"));

		return label;
	}

	//------------------------------------------------------------------------------------------------
	static string GetGroup()
	{
		return s_sGroup;
	}
}
