//! Decides on the server whether a player may carry an item (design: Arsenal whitelist, rule model).
//! Profile of the player: the role's "whitelist", else the faction's default, else the "*" default.
//! - With a profile: a group releases the item's category (narrowed by the group's "allow" if it has one), or the
//!   prefab is in any "allow"; "deny" wins; with "ammo": "derived" magazines that fit an allowed weapon's well pass.
//! - Without a profile: every role may carry what its faction's arsenal offers, other catalogued items as well
//!   (items of other factions stay allowed until arsenal.enemyWeapons/enemyClothing exist).
//! - Items no arsenal catalog lists follow "unclassified" (default deny), unless a profile allows the prefab.
//! The Game Master is exempt.
class QM_RuleEngine
{
	//------------------------------------------------------------------------------------------------
	//! Server: may this player carry the prefab? The Game Master always may.
	//! \param[out] reason why the item is not allowed, for the log and the player's notification
	static bool IsAllowed(int playerId, notnull IEntity character, ResourceName prefab, out string reason)
	{
		if (prefab.IsEmpty() || IsGameMaster(playerId))
			return true;

		string factionKey;
		SCR_Faction faction = FactionOf(character);
		if (faction)
			factionKey = faction.GetFactionKey();

		QM_RuleStore rules = QM_RuleStore.Get();
		return Evaluate(ProfileOf(playerId, factionKey), rules.AllowsUnclassified(), QM_Config.Get().m_bArsenalMedicalKits, prefab, reason);
	}

	//------------------------------------------------------------------------------------------------
	//! The rule model itself, the same on the server and on the owner (QM_ClientRules): no player, file or GM lookups
	//! \param profile the player's profile, null if neither the role nor the faction names one
	//! \param unclassifiedAllow "unclassified": "allow" in whitelist.json
	//! \param medicalKitsAllow arsenal.medicalKits in config.json; false takes medical kits out before any profile
	static bool Evaluate(QM_RuleProfile profile, bool unclassifiedAllow, bool medicalKitsAllow, ResourceName prefab, out string reason)
	{
		if (prefab.IsEmpty())
			return true;

		if (!medicalKitsAllow && QM_ItemDatabase.Get().IsMedicalKit(prefab))
		{
			reason = "medical kits are off (arsenal.medicalKits: false)";
			return false;
		}

		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		string guid = QM_LoadoutApplier.ToGuid(prefab);

		if (profile && profile.m_Deny.Contains(guid))
		{
			reason = string.Format("denied by profile '%1'", profile.m_sId);
			return false;
		}

		bool catalogued = info && info.m_bCatalogued;
		if (!profile)
		{
			if (catalogued || unclassifiedAllow)
				return true;

			reason = "in no arsenal catalog (unclassified: deny)";
			return false;
		}

		string category = QM_ItemCategory.MISC;
		if (info)
			category = info.m_sCategory;

		if (AllowsByGroups(profile, category, guid))
		{
			if (catalogued || unclassifiedAllow || IsInAnyAllow(profile, guid))
				return true;

			reason = "in no arsenal catalog (unclassified: deny)";
			return false;
		}

		if (profile.m_bDerivedAmmo && category == QM_ItemCategory.AMMO && FitsAllowedWeapon(profile, info))
			return true;

		reason = string.Format("%1 is not allowed by profile '%2'", category, profile.m_sId);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the player's profile, or null if neither the role nor the faction names one
	static QM_RuleProfile ProfileOf(int playerId, string factionKey)
	{
		QM_RuleStore rules = QM_RuleStore.Get();
		QM_Role role = QM_RoleService.GetRole(playerId);
		if (role && !role.m_sWhitelist.IsEmpty())
		{
			QM_RuleProfile own = rules.FindProfile(role.m_sWhitelist);
			if (own)
				return own;
		}

		return rules.FindProfile(rules.GetFactionDefault(factionKey));
	}

	//------------------------------------------------------------------------------------------------
	static bool IsGameMaster(int playerId)
	{
		SCR_EditorManagerCore core = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!core)
			return false;

		// SCR_EditorManagerCore.c:242, SCR_EditorManagerEntity.c:539: an unlimited editor is the Game Master
		SCR_EditorManagerEntity editor = core.GetEditorManager(playerId);
		return editor && !editor.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	//! Characters carry SCR_CharacterFactionAffiliationComponent, which is no SCR_FactionAffiliationComponent;
	//! both derive from FactionAffiliationComponent (SCR_CharacterFactionAffiliationComponent.c:6)
	static SCR_Faction FactionOf(IEntity character)
	{
		if (!character)
			return null;

		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(character.FindComponent(FactionAffiliationComponent));
		if (!affiliation)
			return null;

		return SCR_Faction.Cast(affiliation.GetAffiliatedFaction());
	}

	//------------------------------------------------------------------------------------------------
	protected static bool AllowsByGroups(notnull QM_RuleProfile profile, string category, string guid)
	{
		foreach (QM_RuleGroup group : profile.m_aGroups)
		{
			if (group.m_aCategories.Contains(category))
			{
				if (group.m_Allow.IsEmpty() || group.m_Allow.Contains(guid))
					return true;
			}
			else if (group.m_aCategories.IsEmpty() && group.m_Allow.Contains(guid))
			{
				return true;
			}
		}

		// "allow" in a group with categories lists prefabs of those categories; a prefab of another category
		// in it is still meant to be allowed
		return IsInAnyAllow(profile, guid);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsInAnyAllow(notnull QM_RuleProfile profile, string guid)
	{
		foreach (QM_RuleGroup group : profile.m_aGroups)
		{
			if (group.m_Allow.Contains(guid))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool FitsAllowedWeapon(notnull QM_RuleProfile profile, QM_ItemInfo magazine)
	{
		if (!magazine || magazine.m_aWells.IsEmpty())
			return false;

		set<string> wells = WellsOf(profile);
		foreach (string well : magazine.m_aWells)
		{
			if (wells.Contains(well))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Wells of every weapon in the item database that the profile allows; cached on the profile
	protected static set<string> WellsOf(notnull QM_RuleProfile profile)
	{
		if (profile.m_Wells)
			return profile.m_Wells;

		set<string> wells = new set<string>();
		array<QM_ItemInfo> items = {};
		QM_ItemDatabase.Get().GetItems(items);
		foreach (QM_ItemInfo item : items)
		{
			if (!QM_ItemDatabase.IsFirearm(item.m_sCategory))
				continue;

			string guid = QM_LoadoutApplier.ToGuid(item.m_sPrefab);
			if (profile.m_Deny.Contains(guid) || !AllowsByGroups(profile, item.m_sCategory, guid))
				continue;

			foreach (string well : item.m_aWells)
				wells.Insert(well);
		}

		profile.m_Wells = wells;
		return wells;
	}
}
