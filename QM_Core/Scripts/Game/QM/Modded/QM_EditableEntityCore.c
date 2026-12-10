//! "Quartermaster" trait in the Game Master's content browser (filter list and the label on the cards), so admins
//! find the QM boxes without a text search. Vanilla reads its labels from EditableEntityCore.conf (m_EntityLabels,
//! SCR_EditableEntityCore.c:39) into maps in Restart (:1255-1349); QM adds its label to that list first, without
//! overriding the vanilla config. The QM prefabs carry the label in m_aAuthoredLabels (E_QM_Locker.et,
//! E_QM_Arsenal.et, as the number of EEditableEntityLabel.QM_TRAIT_QUARTERMASTER).
modded enum EEditableEntityLabel
{
	QM_TRAIT_QUARTERMASTER = 74210,
}

modded class SCR_EditableEntityCoreLabelSetting
{
	//------------------------------------------------------------------------------------------------
	//! A trait label as the vanilla ones are configured (EditableEntityCore.conf:832-841)
	static SCR_EditableEntityCoreLabelSetting QM_CreateTrait(EEditableEntityLabel label, SCR_UIInfo info)
	{
		SCR_EditableEntityCoreLabelSetting setting = new SCR_EditableEntityCoreLabelSetting();
		setting.m_Info = info;
		setting.m_LabelType = label;
		setting.m_LabelGroupType = EEditableEntityLabelGroup.TRAIT;
		setting.m_bFilterEnabled = true;
		return setting;
	}
}

modded class SCR_EditableEntityCore
{
	protected static const ResourceName QM_ICON = "{CEB75C83E37697CE}UI/Textures/QM/QM_Icon.edds";

	//------------------------------------------------------------------------------------------------
	override void Restart()
	{
		if (m_EntityLabels && !QM_HasLabel(EEditableEntityLabel.QM_TRAIT_QUARTERMASTER))
		{
			SCR_UIInfo info = SCR_UIInfo.CreateInfo("#QM_Settings_Category", "#QM_Editor_TraitDescription", QM_ICON);
			// First in the list: the cards show the label that comes first in its group (QM before Arsenal)
			m_EntityLabels.InsertAt(SCR_EditableEntityCoreLabelSetting.QM_CreateTrait(EEditableEntityLabel.QM_TRAIT_QUARTERMASTER, info), 0);
		}

		super.Restart();
	}

	//------------------------------------------------------------------------------------------------
	protected bool QM_HasLabel(EEditableEntityLabel label)
	{
		foreach (SCR_EditableEntityCoreLabelSetting setting : m_EntityLabels)
		{
			if (setting && setting.GetLabelType() == label)
				return true;
		}

		return false;
	}
}
