//! QM settings page: greys out single values of a choice (QM_SettingsEditorAttributes.IsChoiceEnabled), for
//! arsenal.ammo "Own role" while QM roles are off (Ben, 18 December 2026). Vanilla creates one toolbox button per
//! value in Init (SCR_ButtonBoxAttributeUIComponent.c:94-97, SCR_ToolboxComponent.GetItem :303); a button is
//! disabled with SCR_WLibComponentBase.SetEnabled (SCR_WLibComponentBase.c:178), and controller navigation skips
//! disabled buttons (SCR_ToolboxComponent.c:286). Other attributes are left alone.
modded class SCR_ButtonBoxAttributeUIComponent
{
	protected QM_SettingChoiceEditorAttribute m_QM_ChoiceAttribute;

	//------------------------------------------------------------------------------------------------
	override void Init(Widget w, SCR_BaseEditorAttribute attribute)
	{
		super.Init(w, attribute);

		m_QM_ChoiceAttribute = QM_SettingChoiceEditorAttribute.Cast(attribute);
		if (!m_QM_ChoiceAttribute)
			return;

		QM_SettingsEditorAttributes.GetOnChoicesChanged().Insert(QM_UpdateChoices);
		// After the page reported its switches (roles.enabled) and after vanilla's DelayedInit
		GetGame().GetCallqueue().CallLater(QM_UpdateChoices, 10);
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_UpdateChoices()
	{
		if (!m_QM_ChoiceAttribute || !m_ToolBoxComponent)
			return;

		array<string> values = {};
		QM_SettingsEditorAttributes.GetChoices(m_QM_ChoiceAttribute.QM_GetKey(), values);
		foreach (int i, string value : values)
		{
			SCR_ButtonBaseComponent button = m_ToolBoxComponent.GetItem(i);
			if (button)
				button.SetEnabled(QM_SettingsEditorAttributes.IsChoiceEnabled(m_QM_ChoiceAttribute.QM_GetKey(), value));
		}
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerDeattached(Widget w)
	{
		if (m_QM_ChoiceAttribute)
		{
			QM_SettingsEditorAttributes.GetOnChoicesChanged().Remove(QM_UpdateChoices);
			GetGame().GetCallqueue().Remove(QM_UpdateChoices);
		}

		super.HandlerDeattached(w);
	}
}
