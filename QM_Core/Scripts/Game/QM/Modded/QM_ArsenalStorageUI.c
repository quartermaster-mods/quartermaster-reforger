//! Arsenal crate view on the client (M4): hides what the role may not take and measures how long the crate takes
//! to list its items. Both paths resolve one preview entity per offered prefab and run on the opening machine only:
//! - a crate opened through its action shows in the vicinity panel: SCR_InventoryStorageBaseUI.GetAllItems
//!   (SCR_InventoryStorageBaseUI.c:1457-1491, arsenal branch when pStorage's owner has an SCR_ArsenalComponent);
//!   Refresh calls it again after every take (:834);
//! - a crate opened as a separate storage: SCR_InventoryOpenedStorageArsenalUI.GetAllItems
//!   (SCR_InventoryOpenedStorageArsenalUI.c:4-28, created at SCR_InventoryMenuUI.c:1847).
//! Both take their prefabs from SCR_ArsenalComponent.GetAvailablePrefabs (SCR_InventoryStorageBaseUI.c:1481,
//! SCR_InventoryOpenedStorageArsenalUI.c:22). While a view builds, QM marks it (Begin/End) and the modded
//! GetAvailablePrefabs drops the prefabs the role may not take, before any preview entity or slot widget exists:
//! hidden items cost nothing. Every other caller of GetAvailablePrefabs (server, arsenal storage manager) gets the
//! full list.
class QM_ArsenalTiming
{
	//! Nesting depth of arsenal views being built (the opened-storage view calls the base view)
	protected static int s_iBuilding;
	protected static int s_iHidden;
	protected static int s_iFiltered;

	//------------------------------------------------------------------------------------------------
	static void Begin()
	{
		if (s_iBuilding == 0)
			s_iHidden = 0;

		s_iBuilding++;
	}

	//------------------------------------------------------------------------------------------------
	static void End()
	{
		if (s_iBuilding > 0)
			s_iBuilding--;
	}

	//------------------------------------------------------------------------------------------------
	//! Called by SCR_ArsenalComponent.GetAvailablePrefabs: removes hidden prefabs while a view builds
	static void Filter(notnull array<ResourceName> prefabs)
	{
		if (s_iBuilding == 0)
			return;

		// A view may ask more than once while it builds; the log counts the last list
		bool hiding = QM_ClientRules.IsHiding();
		bool filtering = QM_ArsenalFilter.IsActive();
		s_iHidden = 0;
		s_iFiltered = 0;
		for (int i = prefabs.Count() - 1; i >= 0; i--)
		{
			ResourceName prefab = prefabs[i];
			if (hiding && !QM_ClientRules.IsAllowed(prefab))
			{
				prefabs.Remove(i);
				s_iHidden++;
				continue;
			}

			QM_ArsenalFilter.NoteListed(prefab);
			if (filtering && !QM_ArsenalFilter.Matches(prefab))
			{
				prefabs.Remove(i);
				s_iFiltered++;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client: removes what the local player's role may not take from a list another arsenal menu asked for
	//! (SCR_ArsenalComponent.GetFilteredArsenalItems outside GetAvailablePrefabs). One set lookup per item: the rules
	//! were evaluated when they arrived (QM_ClientRules.Build).
	static void FilterItems(notnull array<SCR_ArsenalItem> items)
	{
		if (!QM_ClientRules.IsHiding())
			return;

		int hidden;
		for (int i = items.Count() - 1; i >= 0; i--)
		{
			SCR_ArsenalItem item = items[i];
			if (item && !QM_ClientRules.IsAllowed(item.GetItemResourceName()))
			{
				items.Remove(i);
				hidden++;
			}
		}

		if (hidden > 0)
			QM_Log.Info("Arsenal", "QM_Arsenal_Filtered", string.Format("another arsenal menu asked for the items: %1 listed, %2 hidden", items.Count(), hidden));
	}

	//! Weapon racks with a QM role: "roleId|faction" -> prefab -> allowed, for the rules in s_RackContext. Racks refresh
	//! every 4 s; the cache keeps that to one rule check per item until the rules change.
	protected static ref map<string, ref map<ResourceName, bool>> s_mRackAllowed;
	protected static QM_RuleContext s_RackContext;

	//------------------------------------------------------------------------------------------------
	//! Server: removes from a weapon rack's list what the arsenal browser switched off for everyone and, for a rack
	//! with a QM role (Game Master attribute "QM: rack shows"), what that role may not take
	static void FilterRack(notnull array<SCR_ArsenalItem> items, string roleId = string.Empty, SCR_Faction faction = null)
	{
		if (!QM_RuleStore.IsLoaded())
			return;

		for (int n = items.Count() - 1; n >= 0; n--)
		{
			SCR_ArsenalItem offered = items[n];
			if (offered && IsOffForEveryone(offered.GetItemResourceName()))
				items.Remove(n);
		}

		if (roleId.IsEmpty())
			return;

		for (int i = items.Count() - 1; i >= 0; i--)
		{
			SCR_ArsenalItem item = items[i];
			if (item && !IsRackAllowed(item.GetItemResourceName(), roleId, faction))
				items.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: may the rack's role take the prefab? True for a rack without a role, or before the rules are loaded.
	static bool IsRackAllowed(ResourceName prefab, string roleId, SCR_Faction faction)
	{
		if (roleId.IsEmpty() || prefab.IsEmpty() || !QM_RuleStore.IsLoaded())
			return true;

		QM_RuleContext context = QM_RuleStore.Get().GetContext();
		if (!s_mRackAllowed || s_RackContext != context)
		{
			s_mRackAllowed = new map<string, ref map<ResourceName, bool>>();
			s_RackContext = context;
		}

		string factionKey;
		if (faction)
			factionKey = faction.GetFactionKey();

		string key = roleId + "|" + factionKey;
		map<ResourceName, bool> allowed = s_mRackAllowed.Get(key);
		if (!allowed)
		{
			allowed = new map<ResourceName, bool>();
			s_mRackAllowed.Set(key, allowed);
		}

		bool result;
		if (allowed.Find(prefab, result))
			return result;

		QM_Role role = QM_RoleService.FindRole(roleId);
		string reason;
		result = QM_RuleEngine.Evaluate(QM_RuleEngine.ProfileOfRole(role, factionKey), context, prefab, reason, factionKey);
		allowed.Set(prefab, result);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! Removes the items whose prefab GUID is in the set
	static void RemoveGuids(notnull array<SCR_ArsenalItem> items, notnull set<string> guids)
	{
		if (guids.IsEmpty())
			return;

		for (int i = items.Count() - 1; i >= 0; i--)
		{
			SCR_ArsenalItem item = items[i];
			if (item && guids.Contains(QM_LoadoutApplier.ToGuid(item.GetItemResourceName())))
				items.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server: did the arsenal browser switch the prefab, or the nearest parent with a rule, off for everyone?
	static bool IsOffForEveryone(ResourceName prefab)
	{
		if (!QM_RuleStore.IsLoaded() || prefab.IsEmpty())
			return false;

		// The nearest rule of the lineage, so an off on a parent prefab empties the rack slots of its children too
		string decidedBy;
		return QM_RuleEngine.ResolveLineage(null, QM_RuleStore.Get().GetContext(), QM_ItemDatabase.Get().LineageOf(prefab), decidedBy) == QM_RuleEngine.RULE_DENY;
	}

	//------------------------------------------------------------------------------------------------
	static void Log(BaseInventoryStorageComponent storage, int items, int ms)
	{
		string crate = "?";
		string faction = "-";
		if (storage && storage.GetOwner())
		{
			IEntity owner = storage.GetOwner();
			if (owner.GetPrefabData())
				crate = FilePath.StripPath(owner.GetPrefabData().GetPrefabName());

			SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(owner.FindComponent(SCR_ArsenalComponent));
			if (arsenal && arsenal.GetAssignedFaction())
				faction = arsenal.GetAssignedFaction().GetFactionKey();
		}

		string filter;
		if (QM_ArsenalFilter.IsActive())
			filter = string.Format(", filter %1 '%2' left out %3", QM_ArsenalFilter.GetGroup(), QM_ArsenalFilter.GetSearch(), s_iFiltered);

		QM_Log.Info("Arsenal", "QM_Arsenal_Opened", string.Format("%1 (faction %2): %3 items listed, %4 hidden%5, in %6 ms", crate, faction, items, s_iHidden, filter, ms));
	}

	//------------------------------------------------------------------------------------------------
	//! Display name of a storage, as SCR_InventoryStorageBaseUI.c:160-166 reads it (often a string table key)
	static string NameOf(BaseInventoryStorageComponent storage)
	{
		ItemAttributeCollection attributes = storage.GetAttributes();
		if (!attributes || !attributes.GetUIInfo())
			return string.Empty;

		return attributes.GetUIInfo().GetName();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsArsenal(BaseInventoryStorageComponent storage)
	{
		return storage && storage.GetOwner() && storage.GetOwner().FindComponent(SCR_ArsenalComponent);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_InventoryStorageBaseUI
{
	//------------------------------------------------------------------------------------------------
	override void GetAllItems(out notnull array<IEntity> pItemsInStorage, BaseInventoryStorageComponent pStorage = null)
	{
		if (!QM_ArsenalTiming.IsArsenal(pStorage))
		{
			// The vicinity panel also shows backpacks and boxes on the ground: no search field there
			QM_ArsenalSearchBar.Show(m_widget, false);
			super.GetAllItems(pItemsInStorage, pStorage);
			return;
		}

		int start = System.GetTickCount();
		QM_ArsenalTiming.Begin();
		super.GetAllItems(pItemsInStorage, pStorage);
		QM_ArsenalTiming.End();
		QM_ArsenalTiming.Log(pStorage, pItemsInStorage.Count(), System.GetTickCount() - start);
		QM_ArsenalSearchBar.Show(m_widget, true);
	}

	//------------------------------------------------------------------------------------------------
	//! A crate shown in the vicinity panel gets its name in the "TextC" title (SCR_InventoryStorageBaseUI.c:1441);
	//! QM adds the active filter group and the Game Master notice
	override protected void FindAndSetTitleName(Widget targetTitle, BaseInventoryStorageComponent targetStorage)
	{
		super.FindAndSetTitleName(targetTitle, targetStorage);
		if (!targetTitle || !QM_ArsenalTiming.IsArsenal(targetStorage) || !QM_ArsenalFilter.HasLabelExtras())
			return;

		TextWidget titleNameWidget = TextWidget.Cast(targetTitle.FindAnyWidget("TextC"));
		if (titleNameWidget)
			titleNameWidget.SetText(QM_ArsenalFilter.Label(QM_ArsenalTiming.NameOf(targetStorage)));
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_InventoryOpenedStorageArsenalUI
{
	//------------------------------------------------------------------------------------------------
	override void GetAllItems(out notnull array<IEntity> pItemsInStorage, BaseInventoryStorageComponent pStorage = null)
	{
		int start = System.GetTickCount();
		QM_ArsenalTiming.Begin();
		super.GetAllItems(pItemsInStorage, pStorage);
		QM_ArsenalTiming.End();
		QM_ArsenalTiming.Log(m_Storage, pItemsInStorage.Count(), System.GetTickCount() - start);
		QM_ArsenalSearchBar.Show(m_widget, true);

		// The opened crate shows its name in "StorageName", set once in Init (SCR_InventoryStorageBaseUI.c:107, 166)
		if (m_wStorageName && m_Storage)
			m_wStorageName.SetText(QM_ArsenalFilter.Label(QM_ArsenalTiming.NameOf(m_Storage)));
	}
}

//------------------------------------------------------------------------------------------------
//! Other arsenal menus and weapon racks (design: Arsenal whitelist, hiding). Mods with an own arsenal menu (Bacon
//! Loadout Editor) read GetFilteredArsenalItems directly; every vanilla caller goes through GetAvailablePrefabs
//! (SCR_ArsenalInventoryStorageManagerComponent.c:129 and :147, SCR_InventoryStorageBaseUI.c:1481,
//! SCR_InventoryOpenedStorageArsenalUI.c:22). So on a client QM filters GetFilteredArsenalItems except while
//! GetAvailablePrefabs runs, which keeps its own path (the crate view filters while it builds, the crate's storage
//! keeps its full list). On the server only weapon racks leave out what the arsenal browser switched off for
//! everyone.
modded class SCR_ArsenalComponent
{
	//! Depth of GetAvailablePrefabs calls: GetFilteredArsenalItems inside them is not filtered
	protected static int s_iQM_InAvailable;

	//! Server: the faction of the player whose arsenal request is being handled (QM arsenal without a faction)
	protected static Faction s_QM_RequestFaction;

	//------------------------------------------------------------------------------------------------
	//! Server: set around the vanilla take and refund RPCs (QM_ResourcePlayerControllerInventoryComponent)
	static void QM_SetRequestFaction(Faction faction)
	{
		s_QM_RequestFaction = faction;
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ArsenalComponent.c:322. A QM arsenal whose locker serves every faction (no faction set) has no faction of its
	//! own: each player sees and takes from the catalogue of their own faction. On a client that is the local
	//! player's faction; on the server the faction of the player whose request runs. A faction set in the Game
	//! Master (vanilla arsenal or QM locker attributes) wins as before.
	override SCR_Faction GetAssignedFaction()
	{
		SCR_Faction faction = super.GetAssignedFaction();
		if (faction)
			return faction;

		IEntity owner = GetOwner();
		if (!owner || !owner.FindComponent(QM_LockerComponent))
			return null;

		if (s_QM_RequestFaction)
			return SCR_Faction.Cast(s_QM_RequestFaction);

		if (!Replication.IsServer() || !GetGame().GetPlayerController())
			return SCR_Faction.Cast(SCR_FactionManager.SGetLocalPlayerFaction());

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ArsenalComponent.c:302; QM only filters while a client arsenal view builds (QM_ArsenalTiming)
	override bool GetAvailablePrefabs(out notnull array<ResourceName> availablePrefabs)
	{
		s_iQM_InAvailable++;
		bool result = super.GetAvailablePrefabs(availablePrefabs);
		s_iQM_InAvailable--;
		QM_ArsenalTiming.Filter(availablePrefabs);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! Arsenal types that mods invent (QM_ItemDatabase.GetModTypes) are set on no crate but the mod's own, so their items
	//! would show nowhere else. QM asks for them as well while vanilla collects the items, then keeps those whose
	//! category the crate carries. The crate's own setting, which is replicated and saved, stays as it was.
	//! \return the crate's own types, for QM_RestoreTypes
	protected int QM_WidenTypes()
	{
		int ownTypes = m_eSupportedArsenalItemTypes;
		m_eSupportedArsenalItemTypes = ownTypes | QM_ItemDatabase.GetModTypes();
		return ownTypes;
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_RestoreTypes(int ownTypes, notnull array<SCR_ArsenalItem> items)
	{
		if (m_eSupportedArsenalItemTypes == ownTypes)
			return;

		m_eSupportedArsenalItemTypes = ownTypes;
		for (int i = items.Count() - 1; i >= 0; i--)
		{
			SCR_ArsenalItem item = items[i];
			if (item && !(item.GetItemType() & ownTypes) && !QM_ItemDatabase.FitsCrateByCategory(item.GetItemResourceName(), ownTypes))
				items.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ArsenalComponent.c:374; the server also checks takes of items no catalog lists with it
	//! (SCR_ResourcePlayerControllerInventoryComponent.c:482). Inside GetFilteredArsenalItems the types are wide already.
	override bool GetFilteredOverwriteArsenalItems(out notnull array<SCR_ArsenalItem> filteredArsenalItems, EArsenalItemDisplayType requiresDisplayType = -1)
	{
		int ownTypes = QM_WidenTypes();
		super.GetFilteredOverwriteArsenalItems(filteredArsenalItems, requiresDisplayType);
		QM_RestoreTypes(ownTypes, filteredArsenalItems);
		return !filteredArsenalItems.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ArsenalComponent.c:351. Both vanilla sources return a new array (SCR_EntityCatalogManagerComponent
	//! GetFilteredArsenalItems, SCR_ArsenalItemListConfig.c:49), so removing from it changes no catalog.
	override bool GetFilteredArsenalItems(out notnull array<SCR_ArsenalItem> filteredArsenalItems, EArsenalItemDisplayType requiresDisplayType = -1)
	{
		int ownTypes = QM_WidenTypes();
		bool result = super.GetFilteredArsenalItems(filteredArsenalItems, requiresDisplayType);
		QM_RestoreTypes(ownTypes, filteredArsenalItems);
		result = !filteredArsenalItems.IsEmpty();
		if (!result || s_iQM_InAvailable > 0)
			return result;

		if (Replication.IsServer())
		{
			SCR_ArsenalDisplayComponent display = SCR_ArsenalDisplayComponent.Cast(this);
			if (display)
				QM_ArsenalTiming.FilterRack(filteredArsenalItems, display.QM_GetRackRole(), GetAssignedFaction());
		}
		else if (!SCR_ArsenalDisplayComponent.Cast(this))
		{
			QM_ArsenalTiming.FilterItems(filteredArsenalItems);
		}

		return !filteredArsenalItems.IsEmpty();
	}
}

//------------------------------------------------------------------------------------------------
//! The crate's own item list is filled while the world loads, before QM knows the arsenal types of mods. Vanilla asks it
//! when a loadout is saved at a crate that only takes its own items (SCR_ArsenalManagerComponent.c:1269).
modded class SCR_ArsenalInventoryStorageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override bool IsPrefabInArsenalStorage(ResourceName item)
	{
		if (super.IsPrefabInArsenalStorage(item))
			return true;

		if (QM_ItemDatabase.GetModTypes() == 0)
			return false;

		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.Cast(GetOwner().FindComponent(SCR_ArsenalComponent));
		if (!arsenal || !QM_ItemDatabase.FitsCrateByCategory(item, arsenal.GetSupportedArsenalItemTypes()))
			return false;

		array<ResourceName> offered = {};
		arsenal.GetAvailablePrefabs(offered);
		return offered.Contains(item);
	}
}

//------------------------------------------------------------------------------------------------
//! Weapon racks on the server: a slot that holds an item switched off for everyone, or one the rack's QM role may not
//! take, counts as invalid, so the next refresh (every m_fRefreshDelay s, SCR_ArsenalDisplayComponent.c EOnInit)
//! removes it and spawns an allowed item (RefreshArsenal: an invalid occupied slot is emptied first)
modded class SCR_ArsenalDisplayComponent
{
	//! Game Master attribute "QM: rack shows" (QM_RackRoleEditorAttribute): only what this role may take; empty: all.
	//! Server only, for the session.
	protected string m_sQM_RackRole;

	//------------------------------------------------------------------------------------------------
	string QM_GetRackRole()
	{
		return m_sQM_RackRole;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: the rack shows only what the role may take (empty: everything its arsenal offers); refills at once
	void QM_SetRackRole(string roleId)
	{
		if (roleId == m_sQM_RackRole)
			return;

		m_sQM_RackRole = roleId;
		ClearArsenal();
		RefreshArsenal(false, GetAssignedFaction());
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla leaves the slots as they are when no item is left (RefreshArsenal returns early): a rack whose role
	//! may take nothing of it is emptied here
	override void RefreshArsenal(bool init = false, SCR_Faction faction = null)
	{
		super.RefreshArsenal(init, faction);
		if (m_sQM_RackRole.IsEmpty() || !Replication.IsServer())
			return;

		array<SCR_ArsenalItem> items = {};
		if (!GetFilteredArsenalItems(items, m_eArsenalItemDisplayType))
			ClearArsenal();
	}

	//------------------------------------------------------------------------------------------------
	override protected bool GetSlotValid(SCR_WeaponRackSlotEntity slotEntity, out bool isEmpty = true)
	{
		bool valid = super.GetSlotValid(slotEntity, isEmpty);
		if (!valid || !Replication.IsServer())
			return valid;

		IEntity item = slotEntity.GetChildren();
		if (!item || !item.GetPrefabData())
			return valid;

		ResourceName prefab = item.GetPrefabData().GetPrefabName();
		if (QM_ArsenalTiming.IsOffForEveryone(prefab))
			return false;

		return QM_ArsenalTiming.IsRackAllowed(prefab, m_sQM_RackRole, GetAssignedFaction());
	}
}

//------------------------------------------------------------------------------------------------
//! The filter key in the inventory (QM_ArsenalFilterNext, Configs/System/chimeraInputCommon.conf)
modded class SCR_InventoryMenuUI
{
	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		QM_ArsenalFilter.Reset();
		super.OnMenuOpen();
		InputManager input = GetGame().GetInputManager();
		input.RemoveActionListener("QM_ArsenalFilterNext", EActionTrigger.DOWN, QM_OnArsenalFilterNext);
		input.AddActionListener("QM_ArsenalFilterNext", EActionTrigger.DOWN, QM_OnArsenalFilterNext);
		QM_ArsenalSearchBar.GetOnSearch().Remove(QM_RefreshArsenalViews);
		QM_ArsenalSearchBar.GetOnSearch().Insert(QM_RefreshArsenalViews);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_InventoryMenuUI.c:3109, removes the vanilla listeners the same way (:3132)
	override protected void Action_CloseInventory()
	{
		GetGame().GetInputManager().RemoveActionListener("QM_ArsenalFilterNext", EActionTrigger.DOWN, QM_OnArsenalFilterNext);
		QM_ArsenalSearchBar.GetOnSearch().Remove(QM_RefreshArsenalViews);
		QM_ArsenalSearchBar.Reset();
		QM_ArsenalFilter.Reset();
		super.Action_CloseInventory();
	}

	//------------------------------------------------------------------------------------------------
	//! A click on the filter button in the navigation bar arrives here (SCR_InventoryMenuUI.c:1320)
	override void OnAction(SCR_InputButtonComponent comp, string action, SCR_InventoryStorageBaseUI pParentStorage = null, int traverseStorageIndex = -1)
	{
		if (action == "QM_ArsenalFilterNext")
		{
			QM_OnArsenalFilterNext();
			return;
		}

		super.OnAction(comp, action, pParentStorage, traverseStorageIndex);
	}

	//------------------------------------------------------------------------------------------------
	//! F alone equips (Inventory_Equip, SCR_InventoryMenuUI.c:1350); with Ctrl it is the filter key and must not
	//! take the focused crate item as well. While the player types into the search field, F is a letter.
	override protected void Action_EquipItem()
	{
		if (GetGame().GetInputManager().GetActionValue("QM_ArsenalFilterModifier") > 0 || QM_ArsenalSearchBar.IsWriting())
			return;

		super.Action_EquipItem();
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_InventoryMenuUI.c:2471 shows the buttons that apply to the focus; QM adds its filter button while an arsenal
	//! crate is open, labelled with the active group
	override void NavigationBarUpdate()
	{
		super.NavigationBarUpdate();
		if (!m_pNavigationBar)
			return;

		bool show = QM_IsArsenalOpen();
		m_pNavigationBar.SetButtonEnabled(QM_ArsenalFilterButton.BUTTON_FILTER, show);
		if (show)
			m_pNavigationBar.SetButtonActionName(QM_ArsenalFilterButton.BUTTON_FILTER, QM_ArsenalFilter.ButtonLabel());
	}

	//------------------------------------------------------------------------------------------------
	//! A crate in the vicinity panel (IsStorageArsenal, :3982) or opened as a separate storage
	protected bool QM_IsArsenalOpen()
	{
		if (m_pStorageLootUI && IsStorageArsenal(m_pStorageLootUI.GetCurrentNavigationStorage()))
			return true;

		foreach (SCR_InventoryOpenedStorageUI openedStorage : m_aOpenedStoragesUI)
		{
			if (SCR_InventoryOpenedStorageArsenalUI.Cast(openedStorage))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One key press arrives twice: through the action listener and through the navigation bar button, which listens
	//! to the same action (SCR_NavigationBarUI.c:153 SetAction, :155 OnNavigation -> OnAction). Calls within
	//! QM_FILTER_REPEAT_MS of the last step count as the same press.
	protected static const int QM_FILTER_REPEAT_MS = 150;
	protected int m_iQM_LastFilterStep = -QM_FILTER_REPEAT_MS;

	protected void QM_OnArsenalFilterNext()
	{
		// While the player types, the edit box keeps Ctrl+F from the inventory (tested 9 December 2026): Enter first

		if (System.GetTickCount() - m_iQM_LastFilterStep < QM_FILTER_REPEAT_MS)
			return;

		// Stamped again after the rebuild: a large crate can hold the frame longer than the window, and the second
		// listener of the same press only runs afterwards
		m_iQM_LastFilterStep = System.GetTickCount();
		if (!QM_ArsenalFilter.Next())
			return;

		QM_RefreshArsenalViews();
		m_iQM_LastFilterStep = System.GetTickCount();
	}

	//------------------------------------------------------------------------------------------------
	protected void QM_RefreshArsenalViews()
	{
		NavigationBarUpdate();

		// Rebuild the crate views (SCR_InventoryStorageBaseUI.Refresh, :777); the filter acts while they list
		if (m_pStorageLootUI)
			m_pStorageLootUI.Refresh();

		foreach (SCR_InventoryOpenedStorageUI openedStorage : m_aOpenedStoragesUI)
		{
			if (SCR_InventoryOpenedStorageArsenalUI.Cast(openedStorage))
				openedStorage.Refresh();
		}
	}
}

//------------------------------------------------------------------------------------------------
class QM_ArsenalFilterButton
{
	static const string BUTTON_FILTER = "QM_ArsenalFilter";
}

//------------------------------------------------------------------------------------------------
//! Adds the filter button to the inventory's navigation bar (SCR_NavigationBarUI.c). The bar builds its buttons from
//! Configs/Inventory/InventoryNavigationBar.conf in FillFromConfig (:115, called at SCR_InventoryMenuUI.c:771); QM
//! appends one entry the same way InitNavButtons (:137) creates them, so no config override is needed.
modded class SCR_NavigationBarUI
{
	//------------------------------------------------------------------------------------------------
	override void FillFromConfig()
	{
		super.FillFromConfig();
		if (!m_aEntries || !m_sConfig.GetPath().Contains("InventoryNavigationBar") || GetButton(QM_ArsenalFilterButton.BUTTON_FILTER))
			return;

		Widget button = GetGame().GetWorkspace().CreateWidgets(m_Layout, GetRootWidget());
		if (!button)
			return;

		SCR_InputButtonComponent comp = SCR_InputButtonComponent.Cast(button.FindHandler(SCR_InputButtonComponent));
		if (!comp)
			return;

		NavigationButtonEntry entry = new NavigationButtonEntry();
		entry.m_sButtonID = QM_ArsenalFilterButton.BUTTON_FILTER;
		entry.m_sAction = "QM_ArsenalFilterNext";
		entry.m_Component = comp;
		comp.SetAction(entry.m_sAction, forceUpdate: true);
		comp.SetLabel(QM_ArsenalFilter.ButtonLabel());
		comp.m_OnActivated.Insert(OnNavigation);
		comp.SetClickedSound(string.Empty);
		comp.SetEnabled(false);
		button.SetVisible(false);
		m_aEntries.Insert(entry);
	}
}
