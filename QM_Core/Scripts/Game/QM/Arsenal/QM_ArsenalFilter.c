//! Category filter for arsenal crates on the client (design: Arsenal whitelist, category filter; M4). One key steps
//! through the groups (QM_ArsenalFilterNext: Ctrl+F, gamepad L3); a weapon group shows its weapons and the
//! magazines that fit them. The filter works with and without item rules and acts where hiding acts, before the
//! crate builds preview entities and slots (QM_ArsenalTiming.Filter). It resets each time the inventory opens.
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

	//------------------------------------------------------------------------------------------------
	//! The steps in order; a local list, no static table (CLAUDE.md rule 3)
	protected static void GetGroups(notnull array<string> outGroups)
	{
		outGroups.Copy({ALL, QM_ItemCategory.RIFLE, QM_ItemCategory.MG, QM_ItemCategory.SNIPER, QM_ItemCategory.LAUNCHER,
			QM_ItemCategory.PISTOL, QM_ItemCategory.AMMO, QM_ItemCategory.GRENADE, QM_ItemCategory.MEDICAL, ATTACHMENTS, CLOTHING, EQUIPMENT});
	}

	//------------------------------------------------------------------------------------------------
	static void Reset()
	{
		s_sGroup = ALL;
		s_GroupWells = null;
		s_Listed = new set<ResourceName>();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsActive()
	{
		return s_sGroup != ALL;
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
	//! Steps to the next group that has an item in the open crates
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
	protected static void Select(string group)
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
	protected static bool HasAny(string group)
	{
		string previous = s_sGroup;
		Select(group);
		bool found;
		foreach (ResourceName prefab : s_Listed)
		{
			if (Matches(prefab))
			{
				found = true;
				break;
			}
		}

		Select(previous);
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! Does the prefab belong to the active group?
	static bool Matches(ResourceName prefab)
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
		return IsActive() || QM_ClientRules.IsGameMasterExempt();
	}

	//------------------------------------------------------------------------------------------------
	//! Header text for a crate: "<crate name> · Filter: MG" while a group is active, followed by
	//! "· GM: Full QM Access" while crates would hide items but the player is Game Master
	static string Label(string crateName)
	{
		// QM_Text translates parameters that are string table keys (the crate name usually is one)
		string label = crateName;
		if (IsActive())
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
		if (IsActive())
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
