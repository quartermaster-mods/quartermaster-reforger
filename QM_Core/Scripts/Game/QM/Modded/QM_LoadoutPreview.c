//! Deploy menu preview of a QM role slot. Vanilla previews a non-arsenal loadout's spawn prefab
//! (SCR_LoadoutPreviewComponent.SetPreviewedLoadout, SCR_LoadoutPreviewComponent.c:39 and 181); a QM slot
//! in Conflict spawns the faction's player character, so the preview shows the role's own character instead
//! (QM_RoleSlotLoadout.QM_GetPreviewPrefab). Display only: the spawn prefab stays as it is.
modded class SCR_LoadoutPreviewComponent
{
	//------------------------------------------------------------------------------------------------
	override IEntity SetPreviewedLoadout(notnull SCR_BasePlayerLoadout loadout, PreviewRenderAttributes attributes = null)
	{
		ResourceName preview = QM_RoleSlotLoadout.QM_GetPreviewPrefab(loadout);
		if (preview.IsEmpty() || !m_bReloadLoadout)
			return super.SetPreviewedLoadout(loadout, attributes);

		// Same preview manager lookup as vanilla (SCR_LoadoutPreviewComponent.c:44-58)
		ChimeraWorld world = GetGame().GetWorld();
		m_PreviewManager = world.GetItemPreviewManager();
		if (!m_PreviewManager)
		{
			Resource resource = Resource.Load(m_sPreviewManager);
			if (resource.IsValid())
				GetGame().SpawnEntityPrefabLocal(resource, world);

			m_PreviewManager = world.GetItemPreviewManager();
			if (!m_PreviewManager)
				return null;
		}

		m_PreviewManager.SetPreviewItemFromPrefab(m_wPreview, preview, attributes);
		return m_PreviewManager.ResolvePreviewEntityForPrefab(preview);
	}
}
