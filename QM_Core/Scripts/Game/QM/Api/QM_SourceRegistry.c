//! One source of truth per subsystem (design: Integration and extension points, sources.* in config.json).
//! Providers register by subsystem and ID; the registry answers which provider is in charge and falls back to
//! QM's own source when the configured one is not registered (QM_Source_Missing).
class QM_SourceRegistry
{
	static const string SUBSYSTEM_ROLES = "roles";
	static const string SUBSYSTEM_KITS = "kits";

	//! ID of QM's own provider in every subsystem
	static const string OWN = "qm";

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
			QM_Log.Warn("Api", "QM_Source_Missing", string.Format("sources.%1 is '%2', but no such provider is registered; QM's own source is used", subsystem, id));
			id = OWN;
		}
		else if (id != OWN)
		{
			QM_Log.Info("Api", "QM_Source_Selected", string.Format("sources.%1: %2", subsystem, providers.Get(id).GetDisplayName()));
		}

		s_mResolved.Set(subsystem, id);
		return id;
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
	//! QM's own providers are registered on first use, so they exist whatever the load order
	protected static void EnsureOwnProviders()
	{
		if (s_mProviders && s_mProviders.Contains(SUBSYSTEM_ROLES) && s_mProviders.Get(SUBSYSTEM_ROLES).Contains(OWN))
			return;

		Register(SUBSYSTEM_ROLES, OWN, new QM_OwnRoleProvider());
		Register(SUBSYSTEM_KITS, OWN, new QM_OwnKitProvider());
	}
}
