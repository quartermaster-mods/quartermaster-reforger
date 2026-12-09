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
		Walk(context, order, counts, 0);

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
	protected static void Walk(notnull LoadContext context, notnull array<ResourceName> order, notnull map<ResourceName, int> counts, int depth)
	{
		ResourceName prefab;
		if (!context.Read(prefab))
			return;

		if (depth > 0 && !prefab.IsEmpty())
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

			int slotCount;
			context.StartMap("slots", slotCount);
			for (int i = 0; i < slotCount; ++i)
			{
				string slotKey;
				if (!context.ReadMapKey(i, slotKey))
					return;

				context.StartObject(slotKey);
				Walk(context, order, counts, depth + 1);
				context.EndObject();
			}

			context.EndMap();
			context.EndObject();
		}

		context.EndArray();
	}
}
