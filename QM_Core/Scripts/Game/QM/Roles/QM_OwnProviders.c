//! QM's own role source: roles.json (QM_RoleStore)
class QM_OwnRoleProvider : QM_RoleProvider
{
	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "QM roles.json";
	}

	//------------------------------------------------------------------------------------------------
	override void GetRoles(notnull array<ref QM_Role> outRoles)
	{
		foreach (QM_Role role : QM_RoleStore.Get().GetRoles())
		{
			outRoles.Insert(role);
		}
	}

	//------------------------------------------------------------------------------------------------
	override QM_Role FindRole(string roleId)
	{
		return QM_RoleStore.Get().Find(roleId);
	}
}

//! QM's own kit source: baseKits in roles.json. It looks the role up in roles.json by ID, so it also serves kits
//! when another source owns the catalog but uses the same role IDs.
class QM_OwnKitProvider : QM_KitProvider
{
	//------------------------------------------------------------------------------------------------
	override string GetDisplayName()
	{
		return "QM baseKits in roles.json";
	}

	//------------------------------------------------------------------------------------------------
	override QM_BaseKitEntry GetBaseKit(notnull QM_Role role, string factionKey)
	{
		QM_Role stored = QM_RoleStore.Get().Find(role.m_sId);
		if (!stored)
			return null;

		return stored.FindBaseKit(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanStoreBaseKits()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override QM_BaseKitEntry StoreBaseKit(notnull QM_Role role, string factionKey, ResourceName characterPrefab, string data)
	{
		QM_Role stored = QM_RoleStore.Get().Find(role.m_sId);
		if (!stored)
			return null;

		stored.SetBaseKit(factionKey, characterPrefab, data);
		if (!QM_RoleStore.Get().Save())
			return null;

		return stored.FindBaseKit(factionKey);
	}
}
