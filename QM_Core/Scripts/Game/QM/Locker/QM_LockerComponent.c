[ComponentEditorProps(category: "QM", description: "QM loadout locker: which faction and which roles this locker serves")]
class QM_LockerComponentClass : ScriptComponentClass
{
}

//! Settings of one loadout locker (design: Loadout locker, loadouts per locker). Empty faction and empty roles:
//! the locker serves every faction and every role, as lockers without this component do.
//! Mission makers set the attributes in the World Editor; a Game Master changes them through the attributes
//! dialog (QM_LockerEditorAttributes.c); QM_LockerStore keeps GM changes across restarts.
//! The server owns the settings. Clients only get the state key, which tells them whether two lockers offer the
//! same (QM_ClientState caches one offer per key).
class QM_LockerComponent : ScriptComponent
{
	[Attribute("", desc: "Faction key this locker serves (for example US); empty: every faction")]
	protected string m_sQM_Faction;

	[Attribute(desc: "Role IDs from roles.json whose loadouts this locker offers; empty: every loadout")]
	protected ref array<string> m_aQM_Roles;

	//! "faction|role1,role2"; empty for an unrestricted locker
	[RplProp(onRplName: "QM_OnStateKeyChanged")]
	protected string m_sQM_StateKey;

	//! Lockers with this component in the world, for QM_LockerStore
	protected static ref array<QM_LockerComponent> s_aLockers;

	//------------------------------------------------------------------------------------------------
	//! \return the component of a locker entity, or null for a locker without one (unrestricted)
	static QM_LockerComponent Find(IEntity locker)
	{
		if (!locker)
			return null;

		return QM_LockerComponent.Cast(locker.FindComponent(QM_LockerComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! Client and server: the state key of a locker; empty for an unrestricted one
	static string GetStateKey(IEntity locker)
	{
		QM_LockerComponent component = Find(locker);
		if (!component)
			return string.Empty;

		return component.m_sQM_StateKey;
	}

	//------------------------------------------------------------------------------------------------
	static int GetAll(notnull array<QM_LockerComponent> outLockers)
	{
		outLockers.Clear();
		if (!s_aLockers)
			return 0;

		foreach (QM_LockerComponent locker : s_aLockers)
		{
			if (locker)
				outLockers.Insert(locker);
		}

		return outLockers.Count();
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		if (!m_aQM_Roles)
			m_aQM_Roles = {};

		if (!s_aLockers)
			s_aLockers = {};

		s_aLockers.Insert(this);

		// Every machine reads the same World Editor attributes; the game mode may not exist yet here, and
		// clients get the server's key through replication anyway
		m_sQM_StateKey = BuildKey(m_sQM_Faction, m_aQM_Roles);

		// QM arsenal: the locker and the vanilla arsenal on the same box share one faction
		if (QM_Authority.IsAuthority() && owner.FindComponent(SCR_ArsenalComponent))
		{
			SCR_FactionAffiliationComponent affiliation = SCR_FactionAffiliationComponent.Cast(owner.FindComponent(SCR_FactionAffiliationComponent));
			if (affiliation)
			{
				affiliation.GetOnFactionChanged().Insert(QM_OnArsenalFactionChanged);
				if (!m_sQM_Faction.IsEmpty())
					affiliation.SetAffiliatedFactionByKey(m_sQM_Faction);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server, QM arsenal: the Game Master set the vanilla arsenal's faction; the locker follows
	//! (SCR_FactionAffiliationComponent's invoker, signature as SCR_ArsenalComponent.OnFactionChanged, :480)
	protected void QM_OnArsenalFactionChanged(FactionAffiliationComponent owner, Faction previousFaction, Faction newFaction)
	{
		string key;
		if (newFaction)
			key = newFaction.GetFactionKey();

		if (key != m_sQM_Faction)
			SetState(key, m_aQM_Roles);
	}

	//------------------------------------------------------------------------------------------------
	//! QM arsenal: the vanilla arsenal on the same box serves the locker's faction
	protected void QM_SyncArsenalFaction()
	{
		IEntity owner = GetOwner();
		if (!owner || !owner.FindComponent(SCR_ArsenalComponent))
			return;

		SCR_FactionAffiliationComponent affiliation = SCR_FactionAffiliationComponent.Cast(owner.FindComponent(SCR_FactionAffiliationComponent));
		if (!affiliation)
			return;

		Faction current = affiliation.GetAffiliatedFaction();
		string currentKey;
		if (current)
			currentKey = current.GetFactionKey();

		if (currentKey == m_sQM_Faction)
			return;

		if (m_sQM_Faction.IsEmpty())
			affiliation.SetAffiliatedFaction(null);
		else
			affiliation.SetAffiliatedFactionByKey(m_sQM_Faction);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the settings follow the server's key, so the attributes dialog shows them there as well
	protected void QM_OnStateKeyChanged()
	{
		string factionKey;
		array<string> roles = {};
		if (!ParseKey(m_sQM_StateKey, factionKey, roles))
			return;

		m_sQM_Faction = factionKey;
		m_aQM_Roles.Copy(roles);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (s_aLockers)
			s_aLockers.RemoveItem(this);

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	//! Faction key; empty: every faction
	string GetFactionKey()
	{
		return m_sQM_Faction;
	}

	//------------------------------------------------------------------------------------------------
	int GetRoles(notnull array<string> outRoles)
	{
		outRoles.Copy(m_aQM_Roles);
		return outRoles.Count();
	}

	//------------------------------------------------------------------------------------------------
	bool IsRestricted()
	{
		return !m_sQM_Faction.IsEmpty() || !m_aQM_Roles.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Faction filter: an empty faction serves everyone
	bool ServesFaction(string factionKey)
	{
		return m_sQM_Faction.IsEmpty() || m_sQM_Faction == factionKey;
	}

	//------------------------------------------------------------------------------------------------
	//! Role filter: without roles every loadout; with roles only loadouts for at least one of them, so a
	//! "medic locker" offers medic loadouts and no open ones
	bool OffersLoadout(notnull QM_Loadout loadout)
	{
		if (m_aQM_Roles.IsEmpty())
			return true;

		foreach (string roleId : m_aQM_Roles)
		{
			if (loadout.IsForRole(roleId))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: changes the settings, replicates the new key and tells QM_LockerStore
	void SetState(string factionKey, notnull array<string> roles)
	{
		if (!QM_Authority.IsAuthority())
			return;

		m_sQM_Faction = factionKey;
		m_aQM_Roles.Copy(roles);
		m_sQM_StateKey = BuildKey(m_sQM_Faction, m_aQM_Roles);
		Replication.BumpMe();
		QM_SyncArsenalFaction();
		QM_LockerStore.OnLockerChanged(this);
		QM_LockerService.PushOffers();
	}

	//------------------------------------------------------------------------------------------------
	//! The settings as one short string, "faction|role1,role2" (also the stored and the API form)
	string Encode()
	{
		return BuildKey(m_sQM_Faction, m_aQM_Roles);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: applies a string from Encode. \return false if it cannot be read
	bool Decode(string state)
	{
		string factionKey;
		array<string> roles = {};
		if (!ParseKey(state, factionKey, roles))
			return false;

		SetState(factionKey, roles);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static string BuildKey(string factionKey, notnull array<string> roles)
	{
		if (factionKey.IsEmpty() && roles.IsEmpty())
			return string.Empty;

		string joined;
		foreach (int i, string roleId : roles)
		{
			if (i > 0)
				joined += ",";

			joined += roleId;
		}

		return factionKey + "|" + joined;
	}

	//------------------------------------------------------------------------------------------------
	static bool ParseKey(string state, out string factionKey, notnull array<string> outRoles)
	{
		outRoles.Clear();
		factionKey = string.Empty;
		if (state.IsEmpty())
			return true;

		int bar = state.IndexOf("|");
		if (bar < 0)
			return false;

		factionKey = state.Substring(0, bar);
		string joined = state.Substring(bar + 1, state.Length() - bar - 1);
		if (!joined.IsEmpty())
			joined.Split(",", outRoles, true);

		return true;
	}
}
