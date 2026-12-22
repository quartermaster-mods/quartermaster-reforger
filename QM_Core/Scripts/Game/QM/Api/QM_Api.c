void QM_PlayerRoleMethod(int playerId, string roleId);
typedef func QM_PlayerRoleMethod;
typedef ScriptInvokerBase<QM_PlayerRoleMethod> QM_PlayerRoleInvoker;

void QM_PlayerResultMethod(int playerId, string id, bool success);
typedef func QM_PlayerResultMethod;
typedef ScriptInvokerBase<QM_PlayerResultMethod> QM_PlayerResultInvoker;

//! Public entry point for other mods (design: Integration and extension points). Server side unless noted.
//! Documented in docs/API.md. After 1.9.0 changes are additive; a breaking change raises VERSION.
class QM_Api
{
	//! Raised only on breaking changes
	static const int VERSION = 1;

	protected static ref QM_PlayerRoleInvoker s_OnRoleSpawned;
	protected static ref QM_PlayerRoleInvoker s_OnRoleLocked;
	protected static ref QM_PlayerRoleInvoker s_OnRoleChanged;
	protected static ref QM_PlayerResultInvoker s_OnBaseKitApplied;
	protected static ref QM_PlayerResultInvoker s_OnLoadoutApplied;

	//------------------------------------------------------------------------------------------------
	//! Registers a provider; call it before the game starts (for example in a modded SCR_BaseGameMode.OnGameStart
	//! before super, or in a component's OnPostInit). The admin selects it with sources.<subsystem> in quartermaster.json.
	//! \param subsystem "roles", "kits", "itemRules" (1.9.0) or "groups" (QM_GroupProvider); "spawn" follows with its milestone
	//! \return false if the ID is taken
	static bool RegisterProvider(string subsystem, string id, notnull QM_Provider provider)
	{
		return QM_SourceRegistry.Register(subsystem, id, provider);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the ID of the provider in charge of a subsystem ("qm" for QM's own)
	static string GetSource(string subsystem)
	{
		return QM_SourceRegistry.GetSourceId(subsystem);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the ID of the player's QM role, or empty for a vanilla loadout. Works on the server.
	static string GetRoleId(int playerId)
	{
		return QM_RoleService.GetRoleId(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the player's QM role, or null
	static QM_Role GetRole(int playerId)
	{
		return QM_RoleService.GetRole(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Fills the role catalog of the source in charge
	static void GetRoles(notnull array<ref QM_Role> outRoles)
	{
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (provider)
			provider.GetRoles(outRoles);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role the player is locked to until the restart, or empty
	static string GetLockedRoleId(int playerId)
	{
		return QM_RoleService.GetLockedRoleId(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Settings of a loadout locker as one short string, for persistence mods that store it with their own data.
	//! \return empty for an unrestricted locker or an entity without QM_LockerComponent
	static string GetLockerState(IEntity locker)
	{
		QM_LockerComponent component = QM_LockerComponent.Find(locker);
		if (!component)
			return string.Empty;

		return component.Encode();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: restores settings read with GetLockerState. \return false if the entity is no QM locker or the
	//! string cannot be read
	static bool SetLockerState(IEntity locker, string state)
	{
		QM_LockerComponent component = QM_LockerComponent.Find(locker);
		if (!component || !QM_Authority.IsAuthority())
			return false;

		return component.Decode(state);
	}

	//------------------------------------------------------------------------------------------------
	//! (playerId, roleId): a player spawned in a QM role
	static QM_PlayerRoleInvoker GetOnRoleSpawned()
	{
		if (!s_OnRoleSpawned)
			s_OnRoleSpawned = new QM_PlayerRoleInvoker();

		return s_OnRoleSpawned;
	}

	//------------------------------------------------------------------------------------------------
	//! (playerId, roleId): a player was locked to a role until the restart
	static QM_PlayerRoleInvoker GetOnRoleLocked()
	{
		if (!s_OnRoleLocked)
			s_OnRoleLocked = new QM_PlayerRoleInvoker();

		return s_OnRoleLocked;
	}

	//------------------------------------------------------------------------------------------------
	//! (playerId, roleId): a player got a new role without respawning (taking another role's locker loadout)
	static QM_PlayerRoleInvoker GetOnRoleChanged()
	{
		if (!s_OnRoleChanged)
			s_OnRoleChanged = new QM_PlayerRoleInvoker();

		return s_OnRoleChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! (playerId, roleId, success): the base kit of a role was applied at spawn
	static QM_PlayerResultInvoker GetOnBaseKitApplied()
	{
		if (!s_OnBaseKitApplied)
			s_OnBaseKitApplied = new QM_PlayerResultInvoker();

		return s_OnBaseKitApplied;
	}

	//------------------------------------------------------------------------------------------------
	//! (playerId, loadoutId, success): a locker loadout was applied
	static QM_PlayerResultInvoker GetOnLoadoutApplied()
	{
		if (!s_OnLoadoutApplied)
			s_OnLoadoutApplied = new QM_PlayerResultInvoker();

		return s_OnLoadoutApplied;
	}
}
