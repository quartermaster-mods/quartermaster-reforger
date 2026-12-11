//! Lets a QM setup row refill its dropdown while the page is open: "Uniform set (X)" lists the sets of the faction
//! just picked in "Uniform faction (X)" (Ben, 11 December 2026). Vanilla fills the combo box once in Init
//! (SCR_DropdownEditorAttributeUIComponent.c:11-61); SCR_ComboBoxComponent.ClearAll and AddItem
//! (SCR_ComboBoxComponent.c:527/516) refill it. Other attributes are left alone.
modded class SCR_DropdownEditorAttributeUIComponent
{
	protected QM_SetupChoiceEditorAttribute m_QM_SetupAttribute;

	//------------------------------------------------------------------------------------------------
	override void Init(Widget w, SCR_BaseEditorAttribute attribute)
	{
		super.Init(w, attribute);

		m_QM_SetupAttribute = QM_SetupChoiceEditorAttribute.Cast(attribute);
		if (m_QM_SetupAttribute)
			m_QM_SetupAttribute.QM_GetOnEntriesChanged().Insert(QM_RefillEntries);
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_RefillEntries(array<string> names, int selected)
	{
		if (!m_ComboBoxComponent || !names)
			return;

		m_ComboBoxComponent.ClearAll();
		foreach (string name : names)
			m_ComboBoxComponent.AddItem(name);

		// As SetFromVar (SCR_DropdownEditorAttributeUIComponent.c:105): no change event, the variable is set already
		m_ComboBoxComponent.SetCurrentItem(selected, false, false);
	}

	//------------------------------------------------------------------------------------------------
	override void HandlerDeattached(Widget w)
	{
		if (m_QM_SetupAttribute)
			m_QM_SetupAttribute.QM_GetOnEntriesChanged().Remove(QM_RefillEntries);

		super.HandlerDeattached(w);
	}
}
