//! QM CMA Compat: Congos Mission Architect's role kits and QM roles, the admin decides who is in charge (sources.roles).
//! - "qm" (default): QM roles in the deploy menu; CMA's kits stay hidden for factions with QM roles.
//! - "cma": this provider, which offers no QM roles. Every faction then shows its own loadouts and CMA's role kits,
//!   the vanilla "Save loadout" (with CMA's "/ role kit") comes back, and QM's arsenal rules apply without a role
//!   profile, the same path as roles.enabled false (QM_RoleService.PublishRoles).
//! CMA is never referenced by class: without it, "cma" simply means no QM roles.

//------------------------------------------------------------------------------------------------
class QM_CMARoleProvider : QM_RoleProvider
{
	static const string ID = "cma";

	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "Congos Mission Architect role kits (no QM roles)";
	}

	//------------------------------------------------------------------------------------------------
	//! No QM roles: CMA's kits and the factions' own loadouts take the deploy menu
	override void GetRoles(notnull array<ref QM_Role> outRoles)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! The arsenal profiles of every roles.json role stay loaded: a kit's player gets one (GetPlayerRoleId)
	override void GetProfileRoles(notnull array<ref QM_Role> outRoles)
	{
		QM_RoleProvider own = QM_RoleProvider.Cast(QM_SourceRegistry.GetById(QM_SourceRegistry.SUBSYSTEM_ROLES, QM_SourceRegistry.OWN));
		if (own)
			own.GetRoles(outRoles);
	}

	//------------------------------------------------------------------------------------------------
	//! Roles of roles.json still name the arsenal profiles a kit's player gets (GetPlayerRoleId)
	override QM_Role FindRole(string roleId)
	{
		QM_RoleProvider own = QM_RoleProvider.Cast(QM_SourceRegistry.GetById(QM_SourceRegistry.SUBSYSTEM_ROLES, QM_SourceRegistry.OWN));
		if (!own)
			return null;

		return own.FindRole(roleId);
	}

	//------------------------------------------------------------------------------------------------
	//! A player who spawned with a CMA role kit gets the roles.json role with the matching icon label, so the
	//! arsenal filters with that role's profile. CMA is asked by name (CMA_KitLoadout.CMA_Role,
	//! CMA_KitLoadout.c:24), the way CMA calls other mods (CMA_Hooks.c:177).
	override string GetPlayerRoleId(int playerId)
	{
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return string.Empty;

		SCR_BasePlayerLoadout any = loadoutManager.GetPlayerLoadout(playerId);
		SCR_FactionPlayerLoadout loadout = SCR_FactionPlayerLoadout.Cast(any);
		if (!loadout || loadout.ClassName() != "CMA_KitLoadout")
		{
			string kind = "none";
			if (any)
				kind = any.ClassName();

			Report(playerId, "loadout " + kind + ", not a CMA kit");
			return string.Empty;
		}

		int cmaRole;
		bool called = GetGame().GetScriptModule().Call(loadout, "CMA_Role", false, cmaRole);
		string label = LabelOf(cmaRole);
		if (label.IsEmpty())
		{
			Report(playerId, string.Format("CMA kit, role %1 (call %2): no matching label", cmaRole, called));
			return string.Empty;
		}

		QM_RoleProvider own = QM_RoleProvider.Cast(QM_SourceRegistry.GetById(QM_SourceRegistry.SUBSYSTEM_ROLES, QM_SourceRegistry.OWN));
		if (!own)
			return string.Empty;

		string factionKey = loadout.GetFactionKey();
		array<ref QM_Role> roles = {};
		own.GetRoles(roles);
		foreach (QM_Role role : roles)
		{
			if (role.m_bActive && role.m_sIconLabel == label && (role.m_sFaction == factionKey || role.m_sFaction == QM_RoleStore.ANY_FACTION))
			{
				Report(playerId, string.Format("CMA kit, role %1 (%2), faction %3: QM role %4", cmaRole, label, factionKey, role.m_sId));
				return role.m_sId;
			}
		}

		Report(playerId, string.Format("CMA kit, role %1 (%2), faction %3: no active QM role with that label", cmaRole, label, factionKey));
		return string.Empty;
	}

	protected ref map<int, string> m_mReported = new map<int, string>();

	//------------------------------------------------------------------------------------------------
	//! Logs the answer for a player when it changes (the arsenal asks often)
	protected void Report(int playerId, string text)
	{
		if (m_mReported.Get(playerId) == text)
			return;

		m_mReported.Set(playerId, text);
		QM_Log.Info("CMA", "QM_CMA_Role", string.Format("player %1: %2", playerId, text));
	}

	//------------------------------------------------------------------------------------------------
	//! CMA role IDs (CMA_Kits.c:292-293) to the vanilla role labels QM roles carry; 0 and the rest have none
	static string LabelOf(int cmaRole)
	{
		switch (cmaRole)
		{
			case 1: case 12: case 13: return "ROLE_LEADER"; // SL, PL, PSG
			case 2: case 17: return "ROLE_SCOUT"; // TL, SCT
			case 3: return "ROLE_RIFLEMAN";
			case 4: return "ROLE_MACHINEGUNNER"; // AR
			case 5: return "ROLE_GRENADIER";
			case 6: case 14: return "ROLE_ANTITANK"; // AT, ATL
			case 7: case 18: return "ROLE_SHARPSHOOTER"; // MM, SNP
			case 8: return "ROLE_MEDIC";
			case 9: return "ROLE_RADIOOPERATOR";
			case 10: case 26: return "ROLE_SAPPER"; // ENG, CE
		}

		return string.Empty;
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_BaseGameMode
{
	//------------------------------------------------------------------------------------------------
	//! Before super: the role table is built at game start and reads the provider in charge
	protected override void OnGameStart()
	{
		QM_Api.RegisterProvider(QM_SourceRegistry.SUBSYSTEM_ROLES, QM_CMARoleProvider.ID, new QM_CMARoleProvider());
		super.OnGameStart();
	}
}
