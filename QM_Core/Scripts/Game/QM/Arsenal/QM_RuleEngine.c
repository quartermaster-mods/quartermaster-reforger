//! Decides on the server whether a player may carry an item (design: Arsenal whitelist, rule model).
//! Profile of the player: the role's "whitelist", else the faction's default, else the "*" default.
//! - Explicit rules first: the nearest "allow" or "deny" in the item's lineage decides (ResolveLineage), so an allow
//!   on the item wins over a deny on its parent prefab and the other way round.
//! - With a profile and no such rule: a group releases the item's category (narrowed by the group's "allow" if it has
//!   one); with "ammo": "derived" magazines that fit an allowed weapon's well pass.
//! - Without a profile: every role may carry what its faction's arsenal offers, other catalogued items as well; the
//!   arsenal browser's on and off for everyone are its explicit rules.
//! - arsenal.enemyWeapons/enemyClothing "block": weapons, ammo and uniforms, vests, helmets of a hostile faction are
//!   denied for every role, unless the profile names the prefab in an "allow".
//! - Items no arsenal catalog lists follow "unclassified" (default deny), unless a profile allows the prefab.
//! The Game Master is exempt.
class QM_RuleEngine
{
	//! GUID of BON Action Animations' Prefabs/AnimatorItems/AnimationPlayerItem_Base.et (BonActionAnimations_5C9758250C8C56F1)
	static const string BON_ANIMATION_ITEM_BASE = "E3F3760211D64DD7";

	//! Results of ResolveLineage
	static const int RULE_NONE = 0;
	static const int RULE_ALLOW = 1;
	static const int RULE_DENY = -1;

	//------------------------------------------------------------------------------------------------
	//! Server: may this player carry the prefab? A Game Master always may with arsenal.gmSeesAll.
	//! \param[out] reason why the item is not allowed, for the log and the player's notification
	static bool IsAllowed(int playerId, notnull IEntity character, ResourceName prefab, out string reason)
	{
		if (prefab.IsEmpty() || IsArsenalExempt(playerId))
			return true;

		string factionKey;
		SCR_Faction faction = FactionOf(character);
		if (faction)
			factionKey = faction.GetFactionKey();

		return Evaluate(ProfileOf(playerId, factionKey), QM_RuleStore.Get().GetContext(), prefab, reason, factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: is the prefab an item of a hostile faction that arsenal.enemyWeapons/enemyClothing block for this
	//! player? The inventory guard asks this for picked up items even with arsenal.guardPickups off.
	static bool IsEnemyBlocked(int playerId, notnull IEntity character, ResourceName prefab, out string reason)
	{
		if (prefab.IsEmpty() || IsArsenalExempt(playerId))
			return false;

		string factionKey;
		SCR_Faction faction = FactionOf(character);
		if (faction)
			factionKey = faction.GetFactionKey();

		reason = EnemyReason(QM_RuleStore.Get().GetContext(), QM_ItemDatabase.Get().FindOrClassify(prefab), factionKey);
		if (reason.IsEmpty())
			return false;

		QM_RuleProfile profile = ProfileOf(playerId, factionKey);
		string decidedBy;
		return ResolveLineage(profile, QM_RuleStore.Get().GetContext(), QM_ItemDatabase.Get().LineageOf(prefab), decidedBy) != RULE_ALLOW;
	}

	//------------------------------------------------------------------------------------------------
	//! \return why the item is blocked as an item of a hostile faction, empty if it is not
	static string EnemyReason(notnull QM_RuleContext context, QM_ItemInfo info, string factionKey)
	{
		if (!info || factionKey.IsEmpty())
			return string.Empty;

		string category = info.m_sCategory;
		bool weapon = QM_ItemDatabase.IsFirearm(category) || category == QM_ItemCategory.AMMO;
		bool clothing = category == QM_ItemCategory.UNIFORM || category == QM_ItemCategory.VEST || category == QM_ItemCategory.HELMET;
		string key;
		if (weapon && context.m_bBlockEnemyWeapons)
			key = "enemyWeapons";
		else if (clothing && context.m_bBlockEnemyClothing)
			key = "enemyClothing";
		else
			return string.Empty;

		string enemy = EnemyFactionOf(info, factionKey);
		if (enemy.IsEmpty())
			return string.Empty;

		return string.Format("item of hostile faction %1 (arsenal.%2: block)", enemy, key);
	}

	//------------------------------------------------------------------------------------------------
	//! An item is the enemy's when the player's own faction catalog does not list it (extraItems included) and the
	//! catalog of a faction hostile to the player's does (Faction.IsFactionEnemy, generated/Faction/Faction.c:18).
	//! Items in no catalog, or only in neutral or friendly factions' catalogs, are not.
	//! \return the hostile faction's key, empty if the item is not the enemy's
	static string EnemyFactionOf(notnull QM_ItemInfo info, string factionKey)
	{
		if (factionKey.IsEmpty() || info.m_aFactions.IsEmpty() || info.m_aFactions.Contains(factionKey))
			return string.Empty;

		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return string.Empty;

		Faction own = factionManager.GetFactionByKey(factionKey);
		if (!own)
			return string.Empty;

		foreach (string key : info.m_aFactions)
		{
			Faction other = factionManager.GetFactionByKey(key);
			if (other && own.IsFactionEnemy(other))
				return key;
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! The rule model itself, the same on the server and on the owner (QM_ClientRules): no player, file or GM lookups
	//! \param profile the player's profile, null if neither the role nor the faction names one
	//! \param context the switches that apply to every profile (QM_RuleContext)
	//! \param factionKey the player's faction, for items of a hostile faction; empty: not checked
	static bool Evaluate(QM_RuleProfile profile, notnull QM_RuleContext context, ResourceName prefab, out string reason, string factionKey = string.Empty)
	{
		if (prefab.IsEmpty())
			return true;

		if (!context.m_bMedicalKitsAllow && QM_ItemDatabase.Get().IsMedicalKit(prefab))
		{
			reason = "medical kits are off (arsenal.medicalKits: false)";
			return false;
		}

		QM_ItemInfo info = QM_ItemDatabase.Get().FindOrClassify(prefab);
		array<string> lineage = QM_ItemDatabase.Get().LineageOf(prefab);

		// BON Action Animations gives its animation items by script; they pass every rule unless the admin turns
		// arsenal.compatBonItems off (Ben, 11 December 2026). Found by the parent prefab's GUID, no class of the mod.
		if (context.m_bBonItemsAllow && lineage.Contains(BON_ANIMATION_ITEM_BASE))
			return true;

		// The nearest rule in the prefab's lineage decides (stage 2, Ben 11 December 2026): an allow on the item wins
		// over a deny on its parent, a deny on the item over an allow on its parent
		string decidedBy;
		int nearest = ResolveLineage(profile, context, lineage, decidedBy);
		if (nearest == RULE_DENY)
		{
			if (profile)
				reason = string.Format("denied by profile '%1'", profile.m_sId);
			else
				reason = "switched off for everyone in the arsenal browser";

			if (decidedBy != lineage[0])
				reason += string.Format(" (rule on parent prefab %1)", decidedBy);

			return false;
		}

		// An "allow" that names the prefab is a deliberate release and wins over the hostile faction block
		string enemy = EnemyReason(context, info, factionKey);
		if (!enemy.IsEmpty() && nearest != RULE_ALLOW)
		{
			reason = enemy;
			return false;
		}

		if (nearest == RULE_ALLOW)
			return true;

		bool catalogued = info && info.m_bCatalogued;
		if (!profile)
		{
			if (catalogued || context.m_bNoProfileUnclassifiedAllow)
				return true;

			reason = "in no arsenal catalog (unclassified: deny)";
			return false;
		}

		string category = QM_ItemCategory.MISC;
		if (info)
			category = info.m_sCategory;

		if (AllowsByGroups(profile, context, category, lineage))
		{
			if (catalogued || context.m_bUnclassifiedAllow)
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
	//! Server: would the player carry more of the prefab than the profile's "max" allows? Checked after IsAllowed.
	//! \param adding 1 for a take that has not happened yet, 0 for an item already in the inventory (inventory guard)
	//! \param[out] max the limit, for the player's notification
	static bool ExceedsMax(int playerId, notnull IEntity character, ResourceName prefab, int adding, out string reason, out int max)
	{
		if (prefab.IsEmpty() || IsArsenalExempt(playerId))
			return false;

		string factionKey;
		SCR_Faction faction = FactionOf(character);
		if (faction)
			factionKey = faction.GetFactionKey();

		QM_RuleProfile profile = ProfileOf(playerId, factionKey);
		if (!profile)
			return false;

		max = profile.MaxOf(QM_LoadoutApplier.ToGuid(prefab));
		if (max < 0)
			return false;

		int carried = CountCarried(character, prefab);
		if (carried + adding <= max)
			return false;

		reason = string.Format("max %1 of profile '%2' reached (carries %3)", max, profile.m_sId, carried);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! How many entities of the prefab the character carries: every managed storage
	//! (InventoryStorageManagerComponent.GetItems, InventoryStorageManagerComponent.c:47), plus the magazine loaded in
	//! each weapon (BaseWeaponComponent.GetCurrentMagazine, BaseWeaponComponent.c:25) in case GetItems leaves it out.
	//! A set, because GetItems can list an item twice (QM_BaseKit).
	static int CountCarried(notnull IEntity character, ResourceName prefab)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 0;

		array<IEntity> listed = {};
		manager.GetItems(listed);
		set<IEntity> items = new set<IEntity>();
		foreach (IEntity item : listed)
		{
			if (!item)
				continue;

			items.Insert(item);
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));
			if (weapon && weapon.GetCurrentMagazine())
				items.Insert(weapon.GetCurrentMagazine().GetOwner());
		}

		string guid = QM_LoadoutApplier.ToGuid(prefab);
		int count;
		foreach (IEntity item : items)
		{
			if (item && QM_LoadoutApplier.ToGuid(QM_InventoryGuard.PrefabOf(item)) == guid)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the player's profile, or null if neither the role nor the faction names one
	static QM_RuleProfile ProfileOf(int playerId, string factionKey)
	{
		// roles.enabled off: no profile, everyone may take everything but the items switched off for everyone
		if (!QM_Config.Get().m_bRolesEnabled)
			return null;

		QM_Role role = QM_RoleService.GetRole(playerId);
		QM_ItemRuleProvider provider = QM_SourceRegistry.GetItemRules();
		if (provider)
			return provider.GetProfile(playerId, role, factionKey);

		// The configured source is missing (QM_Source_Missing): sources.itemRuleFallback decides, so a missing
		// source never opens the arsenal by accident
		if (QM_Config.Get().m_sItemRuleFallback == QM_Config.ITEM_RULE_FALLBACK_UNFILTERED)
			return null;

		return LockAllProfile();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the profile a role gets in a faction, without a player (weapon rack shows a role, QM_RackRole)
	static QM_RuleProfile ProfileOfRole(QM_Role role, string factionKey)
	{
		QM_ItemRuleProvider provider = QM_SourceRegistry.GetItemRules();
		if (provider)
			return provider.GetProfile(0, role, factionKey);

		if (QM_Config.Get().m_sItemRuleFallback == QM_Config.ITEM_RULE_FALLBACK_UNFILTERED)
			return null;

		return LockAllProfile();
	}

	protected static ref QM_RuleProfile s_LockAll;

	//------------------------------------------------------------------------------------------------
	//! A profile without groups: every item is refused (sources.itemRuleFallback "lockAll")
	static QM_RuleProfile LockAllProfile()
	{
		if (!s_LockAll)
		{
			s_LockAll = new QM_RuleProfile();
			s_LockAll.m_sId = "lockAll";
		}

		return s_LockAll;
	}

	//------------------------------------------------------------------------------------------------
	//! A server admin for QM: the vanilla role ADMINISTRATOR, given by #login, the admins list of the server config and
	//! tools such as Server Admin Tools (its admins get ADMINISTRATOR and SESSION_ADMINISTRATOR). Admins elected by a vote
	//! only get SESSION_ADMINISTRATOR (SCR_VotingAdmin.c:16) and do not count: QM settings are saved to the server's files.
	static bool IsServerAdmin(int playerId)
	{
		return GetGame().GetPlayerManager().HasPlayerRole(playerId, EPlayerRole.ADMINISTRATOR);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: do the item rules leave this player out? Only a Game Master, and only with arsenal.gmSeesAll (Ben,
	//! 10 December 2026; before 1.9.1 every Game Master was left out)
	static bool IsArsenalExempt(int playerId)
	{
		return QM_Config.Get().m_bArsenalGmSeesAll && IsGameMaster(playerId);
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
	//! \param context null where only weapons are asked (derived ammo): medical_ifak does not matter there
	//! \param lineage the item's GUID and those of its parent prefabs (QM_ItemDatabase.LineageOf)
	protected static bool AllowsByGroups(notnull QM_RuleProfile profile, QM_RuleContext context, string category, notnull array<string> lineage)
	{
		// medical_ifak releases the medical items of the IFAK list (whitelist.json "medicalIfak")
		bool ifakItem = context && category == QM_ItemCategory.MEDICAL && context.m_Ifak.Contains(lineage[0]);
		foreach (QM_RuleGroup group : profile.m_aGroups)
		{
			if (group.m_aCategories.Contains(category) || (ifakItem && group.m_aCategories.Contains(QM_ItemCategory.MEDICAL_IFAK)))
			{
				if (group.m_Allow.IsEmpty() || NamesAny(group.m_Allow, lineage))
					return true;
			}
			else if (group.m_aCategories.IsEmpty() && NamesAny(group.m_Allow, lineage))
			{
				return true;
			}
		}

		// "allow" in a group with categories lists prefabs of those categories; a prefab of another category
		// in it is still meant to be allowed
		return IsInAnyAllow(profile, lineage);
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest rule in the lineage (QM_ItemDatabase.LineageOf, the item first, then its parents): with a profile its
	//! allow lists and deny, without one the arsenal browser's on and off for everyone. The first prefab of the chain
	//! that a rule names decides; an allow and a deny on the same prefab: allow (QM_ArsenalBrowser.Fold removes such a
	//! deny anyway). The rule engine, the arsenal browser, crate and rack filters and the inventory guard all decide
	//! through here, so they cannot disagree.
	//! \param context null: no player without a profile is asked (derived ammo)
	//! \param[out] decidedBy GUID of the prefab whose rule decided, empty for RULE_NONE
	//! \return RULE_ALLOW, RULE_DENY or RULE_NONE (no rule names the item or a parent: categories decide)
	static int ResolveLineage(QM_RuleProfile profile, QM_RuleContext context, notnull array<string> lineage, out string decidedBy)
	{
		foreach (string guid : lineage)
		{
			bool allow;
			bool deny;
			if (profile)
			{
				deny = profile.m_Deny.Contains(guid);
				foreach (QM_RuleGroup group : profile.m_aGroups)
				{
					if (group.m_Allow.Contains(guid))
					{
						allow = true;
						break;
					}
				}
			}
			else if (context)
			{
				allow = context.m_NoProfileAllow.Contains(guid);
				deny = context.m_NoProfileDeny.Contains(guid);
			}

			if (allow || deny)
			{
				decidedBy = guid;
				if (allow)
					return RULE_ALLOW;

				return RULE_DENY;
			}
		}

		return RULE_NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsInAnyAllow(notnull QM_RuleProfile profile, notnull array<string> lineage)
	{
		foreach (QM_RuleGroup group : profile.m_aGroups)
		{
			if (NamesAny(group.m_Allow, lineage))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Does the list name the prefab or one of the prefabs it inherits from?
	protected static bool NamesAny(notnull set<string> list, notnull array<string> lineage)
	{
		if (list.IsEmpty())
			return false;

		foreach (string guid : lineage)
		{
			if (list.Contains(guid))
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

			array<string> lineage = QM_ItemDatabase.Get().LineageOf(item.m_sPrefab);
			string decidedBy;
			int nearest = ResolveLineage(profile, null, lineage, decidedBy);
			if (nearest == RULE_DENY || (nearest == RULE_NONE && !AllowsByGroups(profile, null, item.m_sCategory, lineage)))
				continue;

			foreach (string well : item.m_aWells)
				wells.Insert(well);
		}

		profile.m_Wells = wells;
		return wells;
	}
}

//------------------------------------------------------------------------------------------------
//! What applies to every profile: built on the server by QM_RuleStore from whitelist.json and quartermaster.json, sent to the
//! owner with the profile (QM_ClientRules)
class QM_RuleContext
{
	//! "unclassified": "allow" in whitelist.json
	bool m_bUnclassifiedAllow;
	//! the same for players without a profile: also true with QM roles off, unless whitelist.json names "unclassified"
	bool m_bNoProfileUnclassifiedAllow;
	//! arsenal.medicalKits in quartermaster.json; false takes medical kits out before any profile
	bool m_bMedicalKitsAllow = true;
	//! arsenal.compatBonItems in quartermaster.json
	bool m_bBonItemsAllow = true;
	//! GUIDs of the IFAK items ("medicalIfak" in whitelist.json, else QM_RuleStore.GetDefaultIfak)
	ref set<string> m_Ifak = new set<string>();
	//! arsenal.enemyWeapons / arsenal.enemyClothing "block" in quartermaster.json
	bool m_bBlockEnemyWeapons;
	bool m_bBlockEnemyClothing;
	//! GUIDs the arsenal browser switched off for everyone; for players without a profile (with a profile they are
	//! in its deny, QM_ArsenalBrowser.FoldInto)
	ref set<string> m_NoProfileDeny = new set<string>();
	//! GUIDs the arsenal browser switched on for everyone; for players without a profile an allow that wins over an
	//! off on a parent prefab (QM_RuleEngine.ResolveLineage). Profiles do not get it: their categories decide (Ben,
	//! 10 December 2026)
	ref set<string> m_NoProfileAllow = new set<string>();
}
