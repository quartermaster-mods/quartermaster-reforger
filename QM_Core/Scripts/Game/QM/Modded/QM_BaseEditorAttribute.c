//! One place for what every QM attribute sets up when its list loads (review 18 December 2026: nine copies of the
//! same lines; moving the loadout settings to their own page meant five edits). Fields of SCR_BaseEditorAttribute
//! (SCR_BaseEditorAttribute.c:6, 12, 15); values the .conf sets are kept.
modded class SCR_BaseEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected void QM_InitAttribute(LocalizedString name, LocalizedString description, ResourceName category, ResourceName layout)
	{
		if (!m_UIInfo)
			m_UIInfo = QM_EditorAttributeUIInfo.Create(name, description);

		if (m_CategoryConfig.IsEmpty())
			m_CategoryConfig = category;

		if (m_Layout.IsEmpty())
			m_Layout = layout;
	}

	//------------------------------------------------------------------------------------------------
	//! A row of the QM settings pages: texts from the key (QM_Setting_<key>_Name/_Description), page by CategoryFor
	protected void QM_InitSetting(string key, ResourceName layout)
	{
		string text = QM_SettingsEditorAttributes.TextKey(key);
		QM_InitAttribute(text + "_Name", text + "_Description", QM_SettingsEditorAttributes.CategoryFor(key), layout);
	}
}
