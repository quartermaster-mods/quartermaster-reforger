//! Deploy menu preview.
//! - A QM role slot: vanilla previews a non-arsenal loadout's spawn prefab (SCR_LoadoutPreviewComponent.SetPreviewedLoadout,
//!   SCR_LoadoutPreviewComponent.c:39 and 181); a QM slot in Conflict spawns the faction's player character, so the
//!   preview shows the role's own character instead (QM_RoleSlotLoadout.QM_GetPreviewPrefab).
//! - A scenario loadout while roles are off and kits.withoutRoles is on: the soldier as he spawns, with the base kit
//!   (no rifle, helmet, vest or backpack; Ben, 11 December 2026). With roles on the role's soldier shows as before.
//! Display only: the spawn prefab stays as it is.
modded class SCR_LoadoutPreviewComponent
{
	//------------------------------------------------------------------------------------------------
	override IEntity SetPreviewedLoadout(notnull SCR_BasePlayerLoadout loadout, PreviewRenderAttributes attributes = null)
	{
		if (!m_bReloadLoadout)
			return super.SetPreviewedLoadout(loadout, attributes);

		ResourceName preview = QM_RoleSlotLoadout.QM_GetPreviewPrefab(loadout);
		bool baseKit = preview.IsEmpty() && QM_ShowsBaseKit(loadout);
		if (preview.IsEmpty() && !baseKit)
			return super.SetPreviewedLoadout(loadout, attributes);

		if (!QM_EnsurePreviewManager())
			return null;

		if (!baseKit)
		{
			m_PreviewManager.SetPreviewItemFromPrefab(m_wPreview, preview, attributes);
			return m_PreviewManager.ResolvePreviewEntityForPrefab(preview);
		}

		// As vanilla for arsenal loadouts (SCR_LoadoutPreviewComponent.c:60-66 and 166)
		ResourceName prefab = loadout.GetLoadoutResource();
		IEntity entity = m_PreviewManager.ResolvePreviewEntityForPrefab(prefab);
		if (!entity)
			return super.SetPreviewedLoadout(loadout, attributes);

		QM_BaseKit.StripPreview(entity);
		m_PreviewManager.SetPreviewItem(m_wPreview, entity, attributes, true);
		return entity;
	}

	//------------------------------------------------------------------------------------------------
	//! A scenario loadout (no QM slot, no saved arsenal loadout) while spawns without a role get the base kit
	protected bool QM_ShowsBaseKit(SCR_BasePlayerLoadout loadout)
	{
		if (!SCR_FactionPlayerLoadout.Cast(loadout) || QM_RoleSlotLoadout.Cast(loadout) || SCR_PlayerArsenalLoadout.Cast(loadout))
			return false;

		SCR_LoadoutManager loadoutManager = GetGame().GetLoadoutManager();
		return loadoutManager && loadoutManager.QM_IsPreviewBaseKit();
	}

	//------------------------------------------------------------------------------------------------
	//! Same preview manager lookup as vanilla (SCR_LoadoutPreviewComponent.c:44-58)
	protected bool QM_EnsurePreviewManager()
	{
		ChimeraWorld world = GetGame().GetWorld();
		m_PreviewManager = world.GetItemPreviewManager();
		if (!m_PreviewManager)
		{
			Resource resource = Resource.Load(m_sPreviewManager);
			if (resource.IsValid())
				GetGame().SpawnEntityPrefabLocal(resource, world);

			m_PreviewManager = world.GetItemPreviewManager();
		}

		return m_PreviewManager != null;
	}
}
