//! One source of truth per subsystem (design: Integration and extension points, sources.* in quartermaster.json).
//! Providers register by subsystem and ID; the registry answers which provider is in charge and falls back to
//! QM's own source when the configured one is not registered (QM_Source_Missing).
class QM_SourceRegistry
{
	static const string SUBSYSTEM_ROLES = "roles";
	static const string SUBSYSTEM_KITS = "kits";
	static const string SUBSYSTEM_ITEM_RULES = "itemRules";
	static const string SUBSYSTEM_GROUPS = "groups";

	//! ID of QM's own provider in every subsystem
	static const string OWN = "qm";
	//! ID of the groups source QM ships: the game mode or a group mod own the groups
	static const string VANILLA = "vanilla";

	//------------------------------------------------------------------------------------------------
	//! The source a subsystem falls back to: "vanilla" for groups, "qm" for the rest
	static string OwnId(string subsystem)
	{
		if (subsystem == SUBSYSTEM_GROUPS)
			return VANILLA;

		return OWN;
	}

	//! subsystem -> provider ID -> provider
	protected static ref map<string, ref map<string, ref QM_Provider>> s_mProviders;

	//! subsystem -> resolved provider ID, filled on first use after the game started
	protected static ref map<string, string> s_mResolved;

	//------------------------------------------------------------------------------------------------
	//! \return false if the ID is already taken in that subsystem
	static bool Register(string subsystem, string id, notnull QM_Provider provider)
	{
		if (!s_mProviders)
			s_mProviders = new map<string, ref map<string, ref QM_Provider>>();

		map<string, ref QM_Provider> providers = s_mProviders.Get(subsystem);
		if (!providers)
		{
			providers = new map<string, ref QM_Provider>();
			s_mProviders.Set(subsystem, providers);
		}

		if (providers.Contains(id))
		{
			QM_Log.Warn("Api", "QM_Source_Duplicate", string.Format("%1 provider '%2' is already registered, %3 ignored", subsystem, id, provider.GetDisplayName()));
			return false;
		}

		providers.Set(id, provider);
		if (s_mResolved)
			s_mResolved.Remove(subsystem);

		QM_Log.Info("Api", "QM_Source_Registered", string.Format("%1 provider '%2': %3", subsystem, id, provider.GetDisplayName()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the provider in charge of the subsystem: the configured one, else QM's own
	static QM_Provider Get(string subsystem)
	{
		EnsureOwnProviders();

		string id = GetSourceId(subsystem);
		map<string, ref QM_Provider> providers = s_mProviders.Get(subsystem);
		if (!providers)
			return null;

		return providers.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the ID of the provider in charge (sources.<subsystem>, or "qm" if that one is missing)
	static string GetSourceId(string subsystem)
	{
		EnsureOwnProviders();

		if (!s_mResolved)
			s_mResolved = new map<string, string>();

		string id;
		if (s_mResolved.Find(subsystem, id))
			return id;

		id = QM_Config.Get().GetSource(subsystem);
		map<string, ref QM_Provider> providers = s_mProviders.Get(subsystem);
		if (!providers || !providers.Contains(id))
		{
			string instead = "QM's own source is used";
			if (subsystem == SUBSYSTEM_ITEM_RULES)
				instead = string.Format("sources.itemRuleFallback '%1' applies", QM_Config.Get().m_sItemRuleFallback);

			QM_Log.Warn("Api", "QM_Source_Missing", string.Format("sources.%1 is '%2', but no such provider is registered; %3", subsystem, id, instead));
			id = OwnId(subsystem);
		}
		else if (id != OwnId(subsystem))
		{
			QM_Log.Info("Api", "QM_Source_Selected", string.Format("sources.%1: %2", subsystem, providers.Get(id).GetDisplayName()));
		}

		s_mResolved.Set(subsystem, id);
		return id;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the provider registered under this ID, in charge or not, or null
	static QM_Provider GetById(string subsystem, string id)
	{
		EnsureOwnProviders();
		map<string, ref QM_Provider> providers = s_mProviders.Get(subsystem);
		if (!providers)
			return null;

		return providers.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	static QM_RoleProvider GetRoles()
	{
		return QM_RoleProvider.Cast(Get(SUBSYSTEM_ROLES));
	}

	//------------------------------------------------------------------------------------------------
	static QM_KitProvider GetKits()
	{
		return QM_KitProvider.Cast(Get(SUBSYSTEM_KITS));
	}

	//------------------------------------------------------------------------------------------------
	static QM_GroupProvider GetGroups()
	{
		return QM_GroupProvider.Cast(Get(SUBSYSTEM_GROUPS));
	}

	//------------------------------------------------------------------------------------------------
	//! \return the item rule provider in charge, or null if the configured one is missing and
	//! sources.itemRuleFallback is not "qm" (QM_ItemRules applies the fallback)
	static QM_ItemRuleProvider GetItemRules()
	{
		if (IsConfiguredMissing(SUBSYSTEM_ITEM_RULES) && QM_Config.Get().m_sItemRuleFallback != QM_Config.ITEM_RULE_FALLBACK_QM)
			return null;

		return QM_ItemRuleProvider.Cast(Get(SUBSYSTEM_ITEM_RULES));
	}

	//------------------------------------------------------------------------------------------------
	//! Forgets which provider is in charge, so the next query reads sources.* again (self-test, config reload)
	static void ClearResolved()
	{
		s_mResolved = null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if quartermaster.json names a provider for the subsystem that is not registered
	static bool IsConfiguredMissing(string subsystem)
	{
		return GetSourceId(subsystem) != QM_Config.Get().GetSource(subsystem);
	}

	//------------------------------------------------------------------------------------------------
	//! QM's own providers are registered on first use, so they exist whatever the load order
	protected static void EnsureOwnProviders()
	{
		if (s_mProviders && s_mProviders.Contains(SUBSYSTEM_ROLES) && s_mProviders.Get(SUBSYSTEM_ROLES).Contains(OWN))
			return;

		Register(SUBSYSTEM_ROLES, OWN, new QM_OwnRoleProvider());
		Register(SUBSYSTEM_KITS, OWN, new QM_OwnKitProvider());
		Register(SUBSYSTEM_ITEM_RULES, OWN, new QM_OwnItemRuleProvider());
		Register(SUBSYSTEM_GROUPS, VANILLA, new QM_GroupProvider());
	}
}
