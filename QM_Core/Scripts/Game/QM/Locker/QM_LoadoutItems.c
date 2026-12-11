//! Item list of a stored loadout for the locker menu preview (M6, design: Loadout locker, optional menu).
//! Server side: walks the loadout model (QM_LoadoutModel) the way vanilla walks a loadout for the supply cost
//! (SCR_PlayerArsenalLoadout.ComputeSuppliesCost, SCR_PlayerArsenalLoadout.c:594). The character itself is left out.
//! The result goes to the client as one string, a line per distinct prefab: "{GUID}\t<count>", in loadout order
//! (GUIDs only, so the answer stays small).
class QM_LoadoutItems
{
	//! Lines beyond this are dropped, so the answer stays a small RPC even for huge modded loadouts
	static const int MAX_LINES = 150;

	//------------------------------------------------------------------------------------------------
	//! \return the encoded item list, empty without a model
	static string Encode(QM_LoadoutModel model)
	{
		if (!model)
			return string.Empty;

		array<ResourceName> order = {};
		map<ResourceName, int> counts = new map<ResourceName, int>();
		Walk(model.m_Root, order, counts, 0, true);

		string encoded;
		foreach (int i, ResourceName prefab : order)
		{
			if (i >= MAX_LINES)
				break;

			encoded += Short(prefab) + "\t" + counts.Get(prefab).ToString() + "\n";
		}

		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! What the locker menu's figure wears and holds (QM_LockerFigure), as lines:
	//! "P\t<character>", "C\t<slot>\t<prefab>" for the clothing slots of the character's loadout storage,
	//! "W\t<slot>\t<prefab>" for the weapon slots, "A\t<weapon slot>\t<slot>\t<prefab>" for weapon attachments.
	//! SCR_CharacterInventoryStorageComponent is an EquipedLoadoutStorageComponent (API: CharacterInventoryStorageComponent).
	static string EncodeAppearance(QM_LoadoutModel model)
	{
		if (!model || model.IsEmpty())
			return string.Empty;

		string encoded = "P\t" + Short(model.m_Root.m_sPrefab) + "\n";
		foreach (QM_LoadoutStorage storage : model.m_Root.m_aStorages)
		{
			bool clothing = storage.m_sClass == "SCR_CharacterInventoryStorageComponent";
			bool weapons = storage.m_sClass == "EquipedWeaponStorageComponent";
			foreach (QM_LoadoutNode node : storage.m_aNodes)
			{
				if (node.m_sPrefab.IsEmpty())
					continue;

				string slotKey = node.m_iSlot.ToString();
				if (clothing)
					encoded += "C\t" + slotKey + "\t" + Short(node.m_sPrefab) + "\n";

				if (!weapons)
					continue;

				encoded += "W\t" + slotKey + "\t" + Short(node.m_sPrefab) + "\n";
				foreach (QM_LoadoutStorage weaponStorage : node.m_aStorages)
				{
					if (weaponStorage.m_sClass != "SCR_WeaponAttachmentsStorageComponent")
						continue;

					foreach (QM_LoadoutNode part : weaponStorage.m_aNodes)
					{
						if (!part.m_sPrefab.IsEmpty())
							encoded += "A\t" + slotKey + "\t" + part.m_iSlot.ToString() + "\t" + Short(part.m_sPrefab) + "\n";
					}
				}
			}
		}

		return encoded;
	}

	//------------------------------------------------------------------------------------------------
	//! "{GUID}path" -> "{GUID}": the client resolves the GUID
	protected static string Short(ResourceName prefab)
	{
		return "{" + QM_LoadoutApplier.ToGuid(prefab) + "}";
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
	protected static void Walk(notnull QM_LoadoutNode node, notnull array<ResourceName> order, notnull map<ResourceName, int> counts, int depth, bool listed, bool counted = true)
	{
		ResourceName prefab = node.m_sPrefab;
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

		foreach (QM_LoadoutStorage storage : node.m_aStorages)
		{
			// A hand flare is a weapon (WT_HANDGUN) whose round sits in its attachment storage; QM lists hand flares as
			// misc items (QM_ItemDatabase.IsHandFlare), so their round is not listed again as ammunition
			bool childrenListed = listed;
			if (depth > 0 && storage.m_sClass == "SCR_WeaponAttachmentsStorageComponent" && QM_ItemDatabase.IsHandFlare(prefab))
				childrenListed = false;

			// Pouches and holders fixed to a vest or belt (cloth nodes) come with it; their contents count
			bool childrenCounted = storage.m_sClass != "ClothNodeStorageComponent";
			foreach (QM_LoadoutNode child : storage.m_aNodes)
				Walk(child, order, counts, depth + 1, childrenListed, childrenCounted);
		}
	}
}
