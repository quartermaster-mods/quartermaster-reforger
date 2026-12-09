//! Item list of a stored loadout for the locker menu preview (M6, design: Loadout locker, optional menu).
//! Server side: walks the loadout string the way vanilla walks it for the supply cost
//! (SCR_PlayerArsenalLoadout.ComputeSuppliesCost, SCR_PlayerArsenalLoadout.c:594): each entity has a "prefab",
//! its "storages" each an "id" and a "slots" map of child entities. The character itself (depth 0) is left out.
//! The result goes to the client as one string, a line per distinct prefab: "<prefab>\t<count>", in loadout order.
class QM_LoadoutItems
{
	//! Lines beyond this are dropped, so the answer stays a small RPC even for huge modded loadouts
	static const int MAX_LINES = 150;

	//------------------------------------------------------------------------------------------------
	//! \return the encoded item list, empty if the loadout string cannot be read
	static string Encode(string loadoutData)
	{
		JsonLoadContext context = new JsonLoadContext(false);
		if (!context.LoadFromString(loadoutData) || !context.StartObject(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_KEY))
			return string.Empty;

		array<ResourceName> order = {};
		map<ResourceName, int> counts = new map<ResourceName, int>();
		Walk(context, order, counts, 0, true);

		string encoded;
		foreach (int i, ResourceName prefab : order)
		{
			if (i >= MAX_LINES)
				break;

			encoded += string.Format("%1\t%2\n", prefab, counts.Get(prefab));
		}

		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! What the locker menu's figure wears and holds (QM_LockerFigure), as lines:
	//! "P\t<character>", "C\t<slot>\t<prefab>" for the clothing slots of the character's loadout storage,
	//! "W\t<slot>\t<prefab>" for the weapon slots, "A\t<weapon slot>\t<slot>\t<prefab>" for weapon attachments.
	//! Storages are told apart by the class name in their "id" (as written by the vanilla arsenal save):
	//! SCR_CharacterInventoryStorageComponent is an EquipedLoadoutStorageComponent (API: CharacterInventoryStorageComponent).
	static string EncodeAppearance(string loadoutData)
	{
		JsonLoadContext context = new JsonLoadContext(false);
		if (!context.LoadFromString(loadoutData) || !context.StartObject(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_KEY))
			return string.Empty;

		// Read takes the key from the variable name (as SCR_PlayerArsenalLoadout.c:594 reads "prefab")
		ResourceName prefab;
		if (!context.Read(prefab) || prefab.IsEmpty())
			return string.Empty;

		string encoded = string.Format("P\t%1\n", prefab);
		int storageCount;
		context.StartArray("storages", storageCount);
		if (storageCount == 0)
			return encoded;

		for (int nStorage = 0; nStorage < storageCount; ++nStorage)
		{
			if (!context.StartObject())
				break;

			string id;
			context.Read(id);
			string kind = StorageClass(id);
			bool clothing = kind == "SCR_CharacterInventoryStorageComponent";
			bool weapons = kind == "EquipedWeaponStorageComponent";

			int slotCount;
			context.StartMap("slots", slotCount);
			for (int i = 0; i < slotCount; ++i)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey))
					break;

				context.StartObject(slotKey);
				prefab = string.Empty;
				context.Read(prefab);
				if (clothing && !prefab.IsEmpty())
					encoded += string.Format("C\t%1\t%2\n", slotKey, prefab);

				if (weapons && !prefab.IsEmpty())
				{
					encoded += string.Format("W\t%1\t%2\n", slotKey, prefab);
					encoded += ReadAttachments(context, slotKey);
				}

				context.EndObject();
			}

			context.EndMap();
			context.EndObject();
		}

		context.EndArray();
		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! "EquipedWeaponStorageComponent:520EA1D2DB118C70" -> "EquipedWeaponStorageComponent"
	protected static ResourceName Braced(string prefab)
	{
		if (prefab.IsEmpty() || prefab.StartsWith("{"))
			return prefab;

		return "{" + prefab + "}";
	}

	//------------------------------------------------------------------------------------------------
	protected static string StorageClass(string id)
	{
		int colon = id.IndexOf(":");
		if (colon < 0)
			return id;

		return id.Substring(0, colon);
	}

	//------------------------------------------------------------------------------------------------
	//! The attachment lines of the weapon whose object the context is in
	protected static string ReadAttachments(notnull LoadContext context, string weaponSlot)
	{
		string encoded;
		int storageCount;
		context.StartArray("storages", storageCount);
		// No "storages" (a pistol without attachments): no array was opened, so none must be closed
		if (storageCount == 0)
			return encoded;

		for (int nStorage = 0; nStorage < storageCount; ++nStorage)
		{
			if (!context.StartObject())
				break;

			string id;
			context.Read(id);
			bool attachments = StorageClass(id) == "SCR_WeaponAttachmentsStorageComponent";

			int slotCount;
			context.StartMap("slots", slotCount);
			for (int i = 0; i < slotCount; ++i)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey))
					break;

				context.StartObject(slotKey);
				ResourceName prefab;
				context.Read(prefab);
				if (attachments && !prefab.IsEmpty())
					encoded += string.Format("A\t%1\t%2\t%3\n", weaponSlot, slotKey, prefab);

				context.EndObject();
			}

			context.EndMap();
			context.EndObject();
		}

		context.EndArray();
		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! Client side: the lines back into prefabs and counts
	static void Decode(string encoded, notnull array<ResourceName> outPrefabs, notnull array<int> outCounts)
	{
		array<string> lines = {};
		encoded.Split("\n", lines, true);
		foreach (string line : lines)
		{
			array<string> parts = {};
			line.Split("\t", parts, false);
			if (parts.Count() != 2 || parts[0].IsEmpty())
				continue;

			outPrefabs.Insert(parts[0]);
			outCounts.Insert(Math.Max(1, parts[1].ToInt()));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! listed: false for the parts of an item that are not separate items (the round inside a hand flare), with
	//! everything inside them. counted: false for this item only, its contents still count (pouches on a vest)
	protected static void Walk(notnull LoadContext context, notnull array<ResourceName> order, notnull map<ResourceName, int> counts, int depth, bool listed, bool counted = true)
	{
		ResourceName prefab;
		if (!context.Read(prefab))
			return;

		if (listed && counted && depth > 0 && !prefab.IsEmpty())
		{
			int count;
			if (counts.Find(prefab, count))
			{
				counts.Set(prefab, count + 1);
			}
			else
			{
				counts.Set(prefab, 1);
				order.Insert(prefab);
			}
		}

		int storageCount;
		context.StartArray("storages", storageCount);
		if (storageCount == 0)
			return;

		for (int nStorage = 0; nStorage < storageCount; ++nStorage)
		{
			if (!context.StartObject())
				return;

			string id;
			if (!context.Read(id))
				return;

			// A hand flare is a weapon (WT_HANDGUN) whose round sits in its attachment storage; QM lists hand flares as
			// misc items (QM_ItemDatabase.IsHandFlare), so their round is not listed again as ammunition
			bool childrenListed = listed;
			if (depth > 0 && StorageClass(id) == "SCR_WeaponAttachmentsStorageComponent" && QM_ItemDatabase.IsHandFlare(Braced(prefab)))
				childrenListed = false;

			// Pouches and holders fixed to a vest or belt (cloth nodes) come with it; their contents count
			bool childrenCounted = StorageClass(id) != "ClothNodeStorageComponent";

			int slotCount;
			context.StartMap("slots", slotCount);
			for (int i = 0; i < slotCount; ++i)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey))
					return;

				context.StartObject(slotKey);
				Walk(context, order, counts, depth + 1, childrenListed, childrenCounted);
				context.EndObject();
			}

			context.EndMap();
			context.EndObject();
		}

		context.EndArray();
	}
}
