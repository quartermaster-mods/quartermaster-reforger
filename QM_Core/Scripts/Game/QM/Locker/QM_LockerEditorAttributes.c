//! Game Master attributes of a QM locker (design: Loadout locker, loadouts per locker): the faction it serves and
//! the roles whose loadouts it offers. Both are server attributes (SCR_BaseEditorAttribute.c:8, m_bIsServer):
//! the server reads and writes QM_LockerComponent; ConfirmEditingServer checks ReadVariable before WriteVariable
//! (SCR_AttributesManagerEditorComponent.c:347-360). gm.rights "editLocker" decides whether they show.
//! They are not in a vanilla attribute list: QM appends them at runtime (modded SCR_AttributesManagerEditorComponent
//! below), so no vanilla config is overridden.
class QM_LockerEditorAttributes
{
	//! SCR_EditorAttributeList with the two attributes (UI info, category, layout)
	static const ResourceName CONFIG = ""; // TODO(Ben): QM_Core/Configs/Editor/QM_LockerAttributes.conf

	//------------------------------------------------------------------------------------------------
	static QM_LockerComponent GetLocker(Managed item)
	{
		SCR_EditableEntityComponent editable = SCR_EditableEntityComponent.Cast(item);
		if (!editable)
			return null;

		return QM_LockerComponent.Find(editable.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	//! Server only (config.json lives there); on clients the attributes are only read for the preview
	static bool MayEdit()
	{
		if (!QM_Authority.IsAuthority())
			return true;

		return QM_Config.Get().HasGmRight(QM_Config.GM_EDIT_LOCKER);
	}

	//------------------------------------------------------------------------------------------------
	//! The factions a locker can be set to, in faction manager order (FactionManager.GetFactionsList,
	//! generated/Faction/FactionManager.c:49): the same list on server and clients. Sub-factions are left out, as
	//! in SCR_BaseFactionEditableAttribute.CreatePresets.
	static int GetFactions(notnull array<Faction> outFactions)
	{
		outFactions.Clear();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return 0;

		array<Faction> all = {};
		factionManager.GetFactionsList(all);
		foreach (Faction faction : all)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (scrFaction && !scrFaction.GetParent())
				outFactions.Insert(faction);
		}

		return outFactions.Count();
	}

	//------------------------------------------------------------------------------------------------
	static int GetRoleChoices(notnull array<string> outIds, notnull array<string> outNames)
	{
		outIds.Clear();
		outNames.Clear();
		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		if (!loadoutManager)
			return 0;

		return loadoutManager.QM_GetRoleChoices(outIds, outNames);
	}

	//------------------------------------------------------------------------------------------------
	//! Loads the attribute list once. \return null if the config is missing
	static SCR_EditorAttributeList LoadList()
	{
		if (CONFIG.IsEmpty())
			return null;

		// As SCR_XPHandlerComponent.c:1039-1040
		Resource container = BaseContainerTools.LoadContainer(CONFIG);
		if (!container || !container.IsValid())
		{
			QM_Log.Warn("Locker", "QM_Locker_AttributesMissing", "cannot load " + CONFIG);
			return null;
		}

		return SCR_EditorAttributeList.Cast(BaseContainerTools.CreateInstanceFromContainer(container.GetResource().ToBaseContainer()));
	}
}

//! "Faction": buttons for every faction plus "All factions" (index 0)
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_LockerFactionEditorAttribute : SCR_BasePresetsEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		QM_LockerComponent locker = QM_LockerEditorAttributes.GetLocker(item);
		if (!locker || !QM_LockerEditorAttributes.MayEdit())
			return null;

		int index;
		array<Faction> factions = {};
		QM_LockerEditorAttributes.GetFactions(factions);
		foreach (int i, Faction faction : factions)
		{
			if (faction.GetFactionKey() == locker.GetFactionKey())
				index = i + 1;
		}

		return SCR_BaseEditorAttributeVar.CreateInt(index);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		QM_LockerComponent locker = QM_LockerEditorAttributes.GetLocker(item);
		if (!var || !locker || !QM_LockerEditorAttributes.MayEdit())
			return;

		string factionKey;
		array<Faction> factions = {};
		QM_LockerEditorAttributes.GetFactions(factions);
		int index = var.GetInt();
		if (index > 0 && index <= factions.Count())
			factionKey = factions[index - 1].GetFactionKey();

		if (factionKey == locker.GetFactionKey())
			return;

		array<string> roles = {};
		locker.GetRoles(roles);
		locker.SetState(factionKey, roles);
		QM_Log.Info("Locker", "QM_Locker_SettingsChanged", string.Format("player %1 set the faction of the locker at %2 to '%3'", playerID, locker.GetOwner().GetOrigin(), factionKey));
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();

		SCR_EditorAttributeFloatStringValueHolder all = new SCR_EditorAttributeFloatStringValueHolder();
		all.SetName("#QM_Locker_AllFactions");
		all.SetFloatValue(0);
		m_aValues.Insert(all);

		array<Faction> factions = {};
		QM_LockerEditorAttributes.GetFactions(factions);
		foreach (int i, Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			SCR_EditorAttributeFloatStringValueHolder value = new SCR_EditorAttributeFloatStringValueHolder();
			value.SetWithUIInfo(scrFaction.GetUIInfo(), i + 1);
			m_aValues.Insert(value);
		}
	}
}

//! "Offered roles": one button per role of the role slot table; none selected means every loadout
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class QM_LockerRolesEditorAttribute : SCR_BaseMultiSelectPresetsEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		QM_LockerComponent locker = QM_LockerEditorAttributes.GetLocker(item);
		if (!locker || !QM_LockerEditorAttributes.MayEdit())
			return null;

		array<string> ids = {};
		array<string> names = {};
		if (QM_LockerEditorAttributes.GetRoleChoices(ids, names) == 0)
			return null;

		// Resets the flags (SCR_BaseMultiSelectPresetsEditorAttribute.ReadVariable)
		super.ReadVariable(item, manager);

		array<string> selected = {};
		locker.GetRoles(selected);
		foreach (string roleId : ids)
		{
			AddOrderedState(selected.Contains(roleId));
		}

		return SCR_BaseEditorAttributeVar.CreateVector(GetFlagVector());
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		QM_LockerComponent locker = QM_LockerEditorAttributes.GetLocker(item);
		if (!var || !locker || !QM_LockerEditorAttributes.MayEdit())
			return;

		// Reads the flags into the ordered state
		super.WriteVariable(item, var, manager, playerID);

		array<string> ids = {};
		array<string> names = {};
		QM_LockerEditorAttributes.GetRoleChoices(ids, names);

		// Roles the table does not offer right now (set in the World Editor, or inactive) stay as they are
		array<string> before = {};
		locker.GetRoles(before);
		array<string> roles = {};
		foreach (string roleId : before)
		{
			if (!ids.Contains(roleId))
				roles.Insert(roleId);
		}

		foreach (string roleId : ids)
		{
			if (GetOrderedState())
				roles.Insert(roleId);
		}

		locker.SetState(locker.GetFactionKey(), roles);
		QM_Log.Info("Locker", "QM_Locker_SettingsChanged", string.Format("player %1 set the roles of the locker at %2 to '%3'", playerID, locker.GetOwner().GetOrigin(), QM_LockerComponent.BuildKey(string.Empty, roles)));
	}

	//------------------------------------------------------------------------------------------------
	override protected void CreatePresets()
	{
		if (!m_aValues)
			m_aValues = {};

		m_aValues.Clear();

		array<string> ids = {};
		array<string> names = {};
		QM_LockerEditorAttributes.GetRoleChoices(ids, names);
		foreach (int i, string name : names)
		{
			SCR_EditorAttributeFloatStringValueHolder value = new SCR_EditorAttributeFloatStringValueHolder();
			value.SetName(name);
			value.SetFloatValue(i);
			m_aValues.Insert(value);
		}
	}
}

//! Appends the QM locker attributes to the attribute list of the edit mode, once per prefab data, on every machine
//! in the same order: attributes are addressed by index between server and client
//! (SCR_AttributesManagerEditorComponent.c:160, :347). The list is built in the class constructor (:35-41);
//! QM adds to it before EOnEditorInit/EOnEditorInitServer initialise the attributes (:983, :1003).
modded class SCR_AttributesManagerEditorComponentClass
{
	protected bool m_bQM_LockerAttributesChecked;

	//! The appended attributes live here; m_aAttributes only points to them
	protected ref SCR_EditorAttributeList m_QM_LockerAttributes;

	//------------------------------------------------------------------------------------------------
	void QM_AppendLockerAttributes()
	{
		if (m_bQM_LockerAttributesChecked)
			return;

		m_bQM_LockerAttributesChecked = true;

		// Only the edit mode, which lists the vanilla entity faction attribute (Edit.conf:186)
		bool editMode;
		foreach (SCR_BaseEditorAttribute attribute : m_aAttributes)
		{
			if (SCR_EntityFactionEditorAttribute.Cast(attribute))
			{
				editMode = true;
				break;
			}
		}

		if (!editMode)
			return;

		m_QM_LockerAttributes = QM_LockerEditorAttributes.LoadList();
		if (m_QM_LockerAttributes)
			m_QM_LockerAttributes.InsertAllAttributes(m_aAttributes);
	}
}

modded class SCR_AttributesManagerEditorComponent
{
	//------------------------------------------------------------------------------------------------
	override void EOnEditorInit()
	{
		QM_AppendLockerAttributes();
		super.EOnEditorInit();
	}

	//------------------------------------------------------------------------------------------------
	override void EOnEditorInitServer()
	{
		QM_AppendLockerAttributes();
		super.EOnEditorInitServer();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_AppendLockerAttributes()
	{
		SCR_AttributesManagerEditorComponentClass data = SCR_AttributesManagerEditorComponentClass.Cast(GetEditorComponentData());
		if (data)
			data.QM_AppendLockerAttributes();
	}
}
