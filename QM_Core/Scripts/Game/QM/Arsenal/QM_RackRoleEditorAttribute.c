//! Game Master attribute "QM: rack shows" on a weapon rack (Ben, 10 December 2026; design: Weapon racks). Index 0:
//! everything the rack's arsenal offers (vanilla, minus what the arsenal browser switched off for everyone); a role:
//! the rack shows only what that role may take (its whitelist profile in the rack's faction), and drops the rest within
//! one refresh. Works with the vanilla rack attributes: the faction (SCR_ArsenalFactionEditorAttribute) and the weapon
//! types (SCR_ArsenalWeaponRackWeaponsEditorAttribute) narrow the list first, so "BWAR, rifles, marksman" is possible.
//! Server attribute (m_bIsServer, SCR_BaseEditorAttribute.c:9); gm.rights "settings". Lasts for the session.
//! The buttons list every role of the role slot table, the same list on server and clients.
//! It is appended through the list in QM_LockerEditorAttributes.CONFIG.
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_RackRoleEditorAttribute : SCR_BasePresetsEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	void QM_Setup()
	{
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create("#QM_Rack_AttrName", "#QM_Rack_AttrDescription");

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = QM_LockerEditorAttributes.CATEGORY_ENTITY;

		if (m_Layout.IsEmpty())
			m_Layout = QM_LockerEditorAttributes.LAYOUT_SELECTION;

		m_iButtonsOnRow = 3;
		m_bUseIcon = false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return the weapon rack's display component (SCR_ArsenalComponent.FindArsenalComponent, as the vanilla rack
	//! attributes, SCR_ArsenalBaseEditorAttribute.c), else null
	protected static SCR_ArsenalDisplayComponent GetRack(Managed item)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(item);
		if (!editable || !editable.GetOwner())
			return null;

		return SCR_ArsenalDisplayComponent.Cast(SCR_ArsenalComponent.FindArsenalComponent(editable.GetOwner()));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool MayChange()
	{
		if (!QM_Authority.IsAuthority())
			return true;

		return QM_Config.Get().HasGmRight(QM_Config.GM_SETTINGS);
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		SCR_ArsenalDisplayComponent rack = GetRack(item);
		if (!rack || !MayChange())
			return null;

		array<string> ids = {};
		array<string> names = {};
		if (QM_LockerEditorAttributes.GetRoleChoices(ids, names) == 0)
			return null;

		return SCR_BaseEditorAttributeVar.CreateInt(ids.Find(rack.QM_GetRackRole()) + 1);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		SCR_ArsenalDisplayComponent rack = GetRack(item);
		if (!var || !rack || !MayChange() || !QM_Authority.IsAuthority())
			return;

		string roleId;
		int index = var.GetInt();
		if (index > 0)
		{
			array<string> ids = {};
			array<string> names = {};
			QM_LockerEditorAttributes.GetRoleChoices(ids, names);
			if (index > ids.Count())
				return;

			roleId = ids[index - 1];
		}

		if (roleId == rack.QM_GetRackRole())
			return;

		rack.QM_SetRackRole(roleId);
		string rackName = "?";
		if (rack.GetOwner().GetPrefabData())
			rackName = FilePath.StripPath(rack.GetOwner().GetPrefabData().GetPrefabName());

		string roleText = roleId;
		if (roleText.IsEmpty())
			roleText = "everything";

		QM_Log.Info("Arsenal", "QM_Rack_Role", string.Format("Game Master %1: weapon rack %2 now shows %3", playerID, rackName, roleText));
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();

		SCR_EditorAttributeFloatStringValueHolder all = new SCR_EditorAttributeFloatStringValueHolder();
		all.SetName("#QM_Rack_All");
		all.SetFloatValue(0);
		m_aValues.Insert(all);

		array<string> ids = {};
		array<string> names = {};
		QM_LockerEditorAttributes.GetRoleChoices(ids, names);
		foreach (int i, string name : names)
		{
			SCR_EditorAttributeFloatStringValueHolder value = new SCR_EditorAttributeFloatStringValueHolder();
			value.SetName(name);
			value.SetFloatValue(i + 1);
			m_aValues.Insert(value);
		}
	}
}
