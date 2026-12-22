//! Provider base classes (design: Integration and extension points). Another mod or a bridge add-on derives from one,
//! registers it with QM_Api.RegisterProvider before the game starts, and the admin picks it in quartermaster.json
//! (sources.*). QM ships its own provider for every subsystem. Enforce Script has no interfaces, so these are base
//! classes whose methods a provider overrides; new methods are only ever added with a default (additive after 1.9.0).

//! Base of every provider
class QM_Provider : Managed
{
	//------------------------------------------------------------------------------------------------
	//! Short human-readable name for the log, e.g. "QM Muster slot list"
	string GetDisplayName()
	{
		return ClassName();
	}
}

//! Source of the role catalog (sources.roles). M3: the catalog; role assignment by a provider follows with QM Muster (M7).
class QM_RoleProvider : QM_Provider
{
	//------------------------------------------------------------------------------------------------
	//! Fills the role catalog, in deploy menu order. Roles with faction "*" apply to every playable faction.
	void GetRoles(notnull array<ref QM_Role> outRoles)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! The roles whose arsenal profiles QM loads (QM_RuleStore); by default the deploy menu's roles. A provider that
	//! offers no slots but names roles through GetPlayerRoleId returns those here.
	void GetProfileRoles(notnull array<ref QM_Role> outRoles)
	{
		GetRoles(outRoles);
	}

	//------------------------------------------------------------------------------------------------
	//! The role of a player who did not spawn from a QM role slot (for example from another mod's kit), for the
	//! arsenal profile; empty for none. Every machine asks for its own player, the server for anyone.
	string GetPlayerRoleId(int playerId)
	{
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the role with this ID, or null
	QM_Role FindRole(string roleId)
	{
		array<ref QM_Role> roles = {};
		GetRoles(roles);
		foreach (QM_Role role : roles)
		{
			if (role.m_sId == roleId)
				return role;
		}

		return null;
	}
}

//! Source of the base kits (sources.kits)
class QM_KitProvider : QM_Provider
{
	//------------------------------------------------------------------------------------------------
	//! \return the base kit of a role for a faction, or null: QM then strips the spawn character to its automatic kit
	QM_BaseKitEntry GetBaseKit(notnull QM_Role role, string factionKey)
	{
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if admins may save base kits at the locker into this source ("Save as base kit")
	bool CanStoreBaseKits()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Stores a captured base kit; only called if CanStoreBaseKits is true
	//! \return the stored entry, or null on failure
	QM_BaseKitEntry StoreBaseKit(notnull QM_Role role, string factionKey, ResourceName characterPrefab, string data)
	{
		return null;
	}
}

//! Source of the item rules (sources.itemRules): which profile applies to a player. QM enforces the profile in the
//! world (crate hiding, take check, inventory guard); the provider only decides what it holds. A provider builds
//! QM_RuleProfile objects itself (groups of categories, allow and deny by prefab GUID, max) and keeps them; QM asks
//! on every check, so return a stored profile rather than a new one.
class QM_ItemRuleProvider : QM_Provider
{
	//------------------------------------------------------------------------------------------------
	//! \param role the player's QM role, null with a vanilla loadout
	//! \return the profile for the player, or null: the faction's arsenal then applies without role limits
	QM_RuleProfile GetProfile(int playerId, QM_Role role, string factionKey)
	{
		return null;
	}
}

//! Source of groups and their radio frequencies (sources.groups). The base class is "vanilla": the game mode or a
//! group mod (GTG Groups and Radios) owns the groups, QM only reads the group's vanilla frequency to retune radios.
//! QM Muster registers "muster", which builds the groups of groups.json at game start. QM Core holds no group data.
class QM_GroupProvider : QM_Provider
{
	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "vanilla groups (game mode or group mod)";
	}

	//------------------------------------------------------------------------------------------------
	//! Server, at game start after the vanilla predefined groups exist (SCR_BaseGameMode.c:824-825,
	//! SCR_GroupsManagerComponent.c:1771): build the provider's groups
	void OnGameStart()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Server: may the player join the group? Called from the vanilla join check (CanPlayerJoinGroup), so a refusal
	//! also stops a request that did not come through the menu.
	//! \param[out] reason short text for the log
	bool MayJoin(int playerId, notnull SCR_AIGroup group, out string reason)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if only listed players may join: such a group is skipped when vanilla puts a player into the
	//! first group with room (SCR_GroupsManagerComponent.GetFirstNotFullForFaction)
	bool IsRestricted(notnull SCR_AIGroup group)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The group's frequencies in kHz, channel 1 first; QM_Radio tunes as many channels as the radio has
	void GetFrequencies(notnull SCR_AIGroup group, notnull array<int> outKHz)
	{
		outKHz.Clear();
		if (group.GetRadioFrequency() > 0)
			outKHz.Insert(group.GetRadioFrequency());
	}
}
