//! QM's own loadout model (stage 2, 11 December 2026). The vanilla loadout string (SCR_PlayerArsenalLoadout) finds
//! every storage by class name plus the GUID of the prefab that defines it, and every item by the slot number it was
//! saved in. Both change with the soldier prefab and the mod order (GRS, SHS, FORTEX add character slots), and the
//! faction is baked into the text. The model keeps the same tree, but:
//! - a storage is found by class name and its position among the storages of that class on its owner
//!   (QM_LoadoutStorage.m_iIndex), not by the defining prefab;
//! - clothing carries its area type (QM_LoadoutNode.m_sArea), so QM_LoadoutWriter puts it into a slot of its kind;
//! - weapon attachments carry their attachment type (QM_LoadoutNode.m_sAttach, read from the prefab), so mods that
//!   add attachment slots and renumber them do not move an attachment into the wrong slot;
//! - prefabs are full resource names, readable in loadouts.json; the faction stays on the loadout, not in the gear.
//! In loadouts.json and roles.json the model is the nested object "gear" (no single long string, so the engine's
//! string limits of rule 11 never apply to it). The vanilla text ("data") is converted once when read.
class QM_LoadoutNode
{
	//! Item prefab, "{GUID}path"; only "{GUID}" when no loaded mod provides it
	ResourceName m_sPrefab;
	//! Slot number in the parent storage when captured; clothing may go elsewhere (m_sArea)
	int m_iSlot = -1;
	//! Clothing: class name of its LoadoutAreaType (BaseLoadoutClothComponent "AreaType"), empty for other items
	string m_sArea;
	//! Weapon attachment: class name of its BaseAttachmentType (WeaponAttachmentAttributes "AttachmentType"), empty for
	//! magazines and other items. Not saved: always read from the prefab as this server loads it (AttachOf).
	string m_sAttach;
	ref array<ref QM_LoadoutStorage> m_aStorages = {};

	//------------------------------------------------------------------------------------------------
	//! Prefabs of this node and everything inside it, this node first
	void CollectPrefabs(notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Insert(m_sPrefab);
		foreach (QM_LoadoutStorage storage : m_aStorages)
		{
			foreach (QM_LoadoutNode child : storage.m_aNodes)
				child.CollectPrefabs(outPrefabs);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return this node and everything inside it
	//! Takes out every item below this node whose prefab no loaded mod provides, with its content (repair).
	//! \param outNames the taken out items (not their content) \param outRemoved prefabs of everything taken out,
	//! content included \param apply false: only count and list, change nothing (the repair preview)
	//! \return how many items were taken out
	int RemoveMissing(notnull array<string> outNames, array<ResourceName> outRemoved = null, bool apply = true)
	{
		int removed;
		foreach (QM_LoadoutStorage storage : m_aStorages)
		{
			for (int i = storage.m_aNodes.Count() - 1; i >= 0; i--)
			{
				QM_LoadoutNode child = storage.m_aNodes[i];
				// As QM_Loadout.FindMissingItems: the GUID alone resolves only while a loaded mod provides it
				ResourceName byGuid = "{" + QM_LoadoutApplier.ToGuid(child.m_sPrefab) + "}";
				if (byGuid.GetPath().IsEmpty())
				{
					outNames.Insert(child.m_sPrefab);
					removed += child.CountItems();
					if (outRemoved)
						child.CollectPrefabs(outRemoved);

					if (apply)
						storage.m_aNodes.Remove(i);
				}
				else
				{
					removed += child.RemoveMissing(outNames, outRemoved, apply);
				}
			}
		}

		return removed;
	}

	//------------------------------------------------------------------------------------------------
	int CountItems()
	{
		int count = 1;
		foreach (QM_LoadoutStorage storage : m_aStorages)
		{
			foreach (QM_LoadoutNode child : storage.m_aNodes)
				count += child.CountItems();
		}

		return count;
	}
}

class QM_LoadoutStorage
{
	//! Class name of the storage component, for example SCR_CharacterInventoryStorageComponent
	string m_sClass;
	//! Position among the storages of this class on the owner, in the order of
	//! SCR_PlayerArsenalLoadout.FindStorageComponents (SCR_PlayerArsenalLoadout.c:233)
	int m_iIndex;
	//! Items in the order they were captured (weapon attachments need it: a bayonet after its muzzle device,
	//! SCR_PlayerArsenalLoadout.GetSlotItems, SCR_PlayerArsenalLoadout.c:314)
	ref array<ref QM_LoadoutNode> m_aNodes = {};
}

class QM_LoadoutModel
{
	//! The character: its prefab and its storages
	ref QM_LoadoutNode m_Root = new QM_LoadoutNode();
	//! Character labels (EEditableEntityLabel) as captured; QM sets the role's labels after applying anyway
	ref array<int> m_aLabels = {};
	//! Weapon slot in the hands, -1 for none
	int m_iActiveWeapon = -1;

	protected static ref map<ResourceName, string> s_mAreas;
	protected static ref map<ResourceName, string> s_mAttachTypes;

	//------------------------------------------------------------------------------------------------
	//! All item prefabs, the character prefab first
	void GetPrefabs(notnull array<ResourceName> outPrefabs)
	{
		m_Root.CollectPrefabs(outPrefabs);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the model holds no character
	bool IsEmpty()
	{
		return m_Root.m_sPrefab.IsEmpty();
	}

	//================================================================================================
	// Capture
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! The character's gear as a model. Vanilla writes the tree (SCR_PlayerArsenalLoadout.ReadLoadoutString,
	//! SCR_PlayerArsenalLoadout.c:200), so storage selection, item order and mods that extend it stay as vanilla has
	//! them; the text is converted right away.
	//! \param[out] vanilla the vanilla text, kept in loadouts.json for one release so older QM versions still read it
	//! \return null on failure
	static QM_LoadoutModel Capture(notnull IEntity character, out string vanillaText)
	{
		vanillaText = QM_LoadoutApplier.Capture(character);
		if (vanillaText.IsEmpty())
			return null;

		string factionKey;
		return FromVanilla(vanillaText, factionKey);
	}

	//================================================================================================
	// Vanilla text (version 1 of QM loadouts)
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Reads a vanilla loadout string the way vanilla applies it (SCR_PlayerArsenalLoadout.ApplyLoadoutString,
	//! SCR_PlayerArsenalLoadout.c:383-520): "arsenalLoadout" with the character node, its labels and active weapon.
	//! \param[out] factionKey the faction the text names
	//! \return null if the text is not readable
	static QM_LoadoutModel FromVanilla(string loadout, out string factionKey)
	{
		if (loadout.IsEmpty())
			return null;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromString(loadout))
			return null;

		context.ReadValue(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTION_KEY, factionKey);
		if (!context.StartObject(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_KEY))
			return null;

		QM_LoadoutModel model = new QM_LoadoutModel();
		if (!ReadVanillaNode(context, model.m_Root, true))
			return null;

		// Read with the variable names vanilla wrote them with (ReadCharacterDataLoadoutString, SCR_PlayerArsenalLoadout.c:349)
		array<EEditableEntityLabel> loadoutLabels = {};
		if (context.Read(loadoutLabels) && loadoutLabels)
		{
			foreach (EEditableEntityLabel label : loadoutLabels)
				model.m_aLabels.Insert(label);
		}

		int activeWeaponIdx;
		context.ReadDefault(activeWeaponIdx, -1);
		model.m_iActiveWeapon = activeWeaponIdx;
		context.EndObject();
		return model;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadVanillaNode(notnull LoadContext context, notnull QM_LoadoutNode node, bool root)
	{
		ResourceName prefab;
		if (!context.Read(prefab))
			return false;

		node.m_sPrefab = FullName(prefab);

		// As vanilla: a node without storages has no "storages" key, StartArray then reports none
		// (SCR_PlayerArsenalLoadout.ApplyEntityStorageString, SCR_PlayerArsenalLoadout.c:441)
		int storageCount;
		context.StartArray("storages", storageCount);
		if (storageCount == 0)
			return true;

		map<string, int> perClass = new map<string, int>();
		for (int nStorage = 0; nStorage < storageCount; nStorage++)
		{
			if (!context.StartObject())
				return false;

			string id;
			if (!context.Read(id))
				return false;

			QM_LoadoutStorage storage = new QM_LoadoutStorage();
			storage.m_sClass = ClassOfId(id);
			storage.m_iIndex = perClass.Get(storage.m_sClass);
			perClass.Set(storage.m_sClass, storage.m_iIndex + 1);
			node.m_aStorages.Insert(storage);

			bool clothing = IsClothingStorage(storage.m_sClass);
			bool weapon = IsWeaponStorage(storage.m_sClass);
			int slotCount;
			if (!context.StartMap("slots", slotCount))
				return false;

			for (int i = 0; i < slotCount; i++)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey) || slotKey.ToInt(-1) == -1)
					return false;

				if (!context.StartObject(slotKey))
					return false;

				QM_LoadoutNode child = new QM_LoadoutNode();
				child.m_iSlot = slotKey.ToInt();
				if (!ReadVanillaNode(context, child, false))
					return false;

				if (clothing)
					child.m_sArea = AreaOf(child.m_sPrefab);
				else if (weapon)
					child.m_sAttach = AttachOf(child.m_sPrefab);

				storage.m_aNodes.Insert(child);
				if (!context.EndObject())
					return false;
			}

			if (!context.EndMap() || !context.EndObject())
				return false;
		}

		return context.EndArray();
	}

	//================================================================================================
	// "gear" in loadouts.json and roles.json
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! Writes the model into the object the caller opened ("gear")
	void Write(notnull SaveContext context)
	{
		WriteNode(context, m_Root);
		context.WriteValue("labels", m_aLabels);
		context.WriteValue("activeWeapon", m_iActiveWeapon);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WriteNode(notnull SaveContext context, notnull QM_LoadoutNode node)
	{
		context.WriteValue("prefab", node.m_sPrefab);
		if (!node.m_sArea.IsEmpty())
			context.WriteValue("area", node.m_sArea);

		// Written as vanilla writes them: no "storages" key without storages, a "slots" map keyed by slot number, also
		// when empty (an empty storage means: remove what is in it)
		int storageCount = node.m_aStorages.Count();
		if (storageCount == 0)
			return;

		context.StartArray("storages", storageCount);
		foreach (QM_LoadoutStorage storage : node.m_aStorages)
		{
			context.StartObject();
			context.WriteValue("class", storage.m_sClass);
			context.WriteValue("index", storage.m_iIndex);
			int slotCount = storage.m_aNodes.Count();
			context.StartMap("slots", slotCount);
			foreach (QM_LoadoutNode child : storage.m_aNodes)
			{
				context.WriteMapKey(child.m_iSlot.ToString());
				context.StartObject();
				WriteNode(context, child);
				context.EndObject();
			}

			context.EndMap();
			context.EndObject();
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! Reads the model from the object the caller opened ("gear")
	//! \return null if it is not readable
	static QM_LoadoutModel Read(notnull LoadContext context)
	{
		QM_LoadoutModel model = new QM_LoadoutModel();
		if (!ReadNode(context, model.m_Root))
			return null;

		array<int> labels = {};
		if (context.ReadValue("labels", labels) && labels)
			model.m_aLabels.Copy(labels);

		int activeWeapon;
		if (context.ReadValue("activeWeapon", activeWeapon))
			model.m_iActiveWeapon = activeWeapon;

		if (model.IsEmpty())
			return null;

		return model;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ReadNode(notnull LoadContext context, notnull QM_LoadoutNode node)
	{
		string prefab;
		if (!context.ReadValue("prefab", prefab))
			return false;

		node.m_sPrefab = FullName(prefab);
		context.ReadValue("area", node.m_sArea);

		int storageCount;
		context.StartArray("storages", storageCount);
		if (storageCount == 0)
			return true;

		for (int nStorage = 0; nStorage < storageCount; nStorage++)
		{
			if (!context.StartObject())
				return false;

			QM_LoadoutStorage storage = new QM_LoadoutStorage();
			context.ReadValue("class", storage.m_sClass);
			context.ReadValue("index", storage.m_iIndex);
			if (storage.m_sClass.IsEmpty())
				return false;

			node.m_aStorages.Insert(storage);
			bool clothing = IsClothingStorage(storage.m_sClass);
			bool weapon = IsWeaponStorage(storage.m_sClass);
			int slotCount;
			if (!context.StartMap("slots", slotCount))
				return false;

			for (int i = 0; i < slotCount; i++)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey) || slotKey.ToInt(-1) == -1)
					return false;

				if (!context.StartObject(slotKey))
					return false;

				QM_LoadoutNode child = new QM_LoadoutNode();
				child.m_iSlot = slotKey.ToInt();
				if (!ReadNode(context, child))
					return false;

				// A hand-written entry without "area" gets it from its prefab
				if (clothing && child.m_sArea.IsEmpty())
					child.m_sArea = AreaOf(child.m_sPrefab);
				else if (weapon)
					child.m_sAttach = AttachOf(child.m_sPrefab);

				storage.m_aNodes.Insert(child);
				if (!context.EndObject())
					return false;
			}

			if (!context.EndMap() || !context.EndObject())
				return false;
		}

		return context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	//! The model as JSON text, for the self-test and for copies (role manager)
	string ToJson()
	{
		JsonSaveContext context = new JsonSaveContext();
		Write(context);
		return context.SaveToString();
	}

	//------------------------------------------------------------------------------------------------
	//! \return null if the text is not readable
	static QM_LoadoutModel FromJson(string json)
	{
		JsonLoadContext context = new JsonLoadContext();
		if (json.IsEmpty() || !context.LoadFromString(json))
			return null;

		return Read(context);
	}

	//------------------------------------------------------------------------------------------------
	//! A deep copy, through the JSON form
	QM_LoadoutModel Copy()
	{
		return FromJson(ToJson());
	}

	//================================================================================================
	// Helpers
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! "{GUID}path" for a bare GUID (servers write bare GUIDs), "{GUID}" alone when no loaded mod has the prefab
	static ResourceName FullName(string prefab)
	{
		if (prefab.IsEmpty())
			return prefab;

		ResourceName braced = prefab;
		if (!prefab.StartsWith("{"))
			braced = "{" + prefab + "}";

		if (braced.Contains("}") && braced.IndexOf("}") == braced.Length() - 1)
		{
			string path = braced.GetPath();
			if (!path.IsEmpty())
				return braced + path;
		}

		return braced;
	}

	//------------------------------------------------------------------------------------------------
	//! File name of a prefab without extension, for logs and notices
	static string NameOf(ResourceName prefab)
	{
		string path = prefab.GetPath();
		if (path.IsEmpty())
			return prefab;

		return FilePath.StripExtension(FilePath.StripPath(path));
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla storage ID "Class:GUID" -> "Class"
	protected static string ClassOfId(string id)
	{
		int colon = id.IndexOf(":");
		if (colon < 0)
			return id;

		return id.Substring(0, colon);
	}

	//------------------------------------------------------------------------------------------------
	//! The character's clothing storage, whose slots take items by area type (EquipedLoadoutStorageComponent)
	static bool IsClothingStorage(string storageClass)
	{
		typename type = storageClass.ToType();
		return type && type.IsInherited(EquipedLoadoutStorageComponent);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsWeaponStorage(string storageClass)
	{
		typename type = storageClass.ToType();
		return type && type.IsInherited(WeaponAttachmentsStorageComponent);
	}

	//------------------------------------------------------------------------------------------------
	//! Attachment type class name of a weapon attachment prefab: InventoryItemComponent "Attributes", its
	//! "CustomAttributes" list, the first entry that is a WeaponAttachmentAttributes, its object "AttachmentType"
	//! (Prefabs/Weapons/Attachments/Muzzle/FlashHider_M16A2/FlashHider_M16_base.et:6-24; the same lookup at runtime:
	//! SCR_InventoryStorageManagerComponent.c:179-183). Empty for magazines and other items.
	static string AttachOf(ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return string.Empty;

		if (!s_mAttachTypes)
			s_mAttachTypes = new map<ResourceName, string>();

		string attach;
		if (s_mAttachTypes.Find(prefab, attach))
			return attach;

		Resource resource = Resource.Load(FullName(prefab));
		if (resource && resource.IsValid())
		{
			IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
			IEntityComponentSource item;
			if (source)
				item = SCR_BaseContainerTools.FindComponentSource(source, InventoryItemComponent);

			BaseContainer attributes;
			if (item)
				attributes = item.GetObject("Attributes");

			// BaseContainerList Count/Get as in SCR_FactionManager.c:510-515
			BaseContainerList custom;
			if (attributes)
				custom = attributes.GetObjectArray("CustomAttributes");

			int count;
			if (custom)
				count = custom.Count();

			for (int i = 0; i < count; i++)
			{
				BaseContainer entry = custom.Get(i);
				typename entryType = entry.GetClassName().ToType();
				if (!entryType || !entryType.IsInherited(WeaponAttachmentAttributes))
					continue;

				BaseContainer attachType = entry.GetObject("AttachmentType");
				if (attachType && attachType.GetClassName().ToType())
				{
					attach = attachType.GetClassName();
					break;
				}
			}
		}

		s_mAttachTypes.Insert(prefab, attach);
		return attach;
	}

	//------------------------------------------------------------------------------------------------
	//! Area type class name of a clothing prefab, from its BaseLoadoutClothComponent source (object "AreaType",
	//! Prefabs/Characters/Core/Headgear_Base.et:58-59, Vest_Base.et:28-29); empty if the prefab is no clothing.
	//! Cached per prefab, filled at runtime (rule 3).
	static string AreaOf(ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return string.Empty;

		if (!s_mAreas)
			s_mAreas = new map<ResourceName, string>();

		string area;
		if (s_mAreas.Find(prefab, area))
			return area;

		Resource resource = Resource.Load(FullName(prefab));
		if (resource && resource.IsValid())
		{
			IEntitySource source = SCR_BaseContainerTools.FindEntitySource(resource);
			IEntityComponentSource cloth;
			if (source)
				cloth = SCR_BaseContainerTools.FindComponentSource(source, BaseLoadoutClothComponent);

			BaseContainer areaType;
			if (cloth)
				areaType = cloth.GetObject("AreaType");

			if (areaType && areaType.GetClassName().ToType())
				area = areaType.GetClassName();
		}

		s_mAreas.Insert(prefab, area);
		return area;
	}
}
