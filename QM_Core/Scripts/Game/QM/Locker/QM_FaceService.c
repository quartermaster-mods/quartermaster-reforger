//! Face choice at the locker (design: Loadout locker, face; Ben, 10 December 2026). A player picks one of the faces
//! of the faction's identity (FactionIdentity.GetVisualIdentities, generated/Identity/FactionIdentity.c:16); the
//! server sets head and body (skin) on the character as vanilla sets the camouflage head
//! (SCR_PlayerArsenalLoadout.ApplyCamouflageToCharacter, SCR_PlayerArsenalLoadout.c:187-196: VisualIdentity.SetHead,
//! CharacterIdentityComponent.CommitChanges) at once and after every spawn. The choice is kept per identity and
//! faction in $profile:Quartermaster/faces.json (Identity IDs: the file stays on the server).
class QM_FaceService
{
	static const string FILE = "$profile:Quartermaster/faces.json";
	protected static const int VERSION = 1;
	protected static const int SAVE_DELAY_MS = 3000;

	//! "identity|faction" -> head prefab
	protected static ref map<string, string> s_mFaces;

	//------------------------------------------------------------------------------------------------
	//! The faces a faction offers, in config order (the same list on server and clients: same mods)
	static void GetFaces(Faction faction, notnull array<ResourceName> heads, array<int> indices = null)
	{
		heads.Clear();
		if (indices)
			indices.Clear();

		if (!faction)
			return;

		FactionIdentity identity = faction.GetFactionIdentity();
		if (!identity)
			return;

		array<ref VisualIdentity> visuals = {};
		identity.GetVisualIdentities(visuals);
		foreach (int i, VisualIdentity visual : visuals)
		{
			if (!visual)
				continue;

			ResourceName head = visual.GetHead();
			if (head.IsEmpty() || heads.Contains(head))
				continue;

			heads.Insert(head);
			if (indices)
				indices.Insert(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The head the character wears now
	static ResourceName GetHead(IEntity character)
	{
		VisualIdentity visual = GetVisual(character);
		if (!visual)
			return ResourceName.Empty;

		return visual.GetHead();
	}

	//------------------------------------------------------------------------------------------------
	protected static VisualIdentity GetVisual(IEntity character)
	{
		if (!character)
			return null;

		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		if (!component)
			return null;

		Identity identity = component.GetIdentity();
		if (!identity)
			return null;

		return identity.GetVisualIdentity();
	}

	//------------------------------------------------------------------------------------------------
	//! Gives the character a fresh copy of the faction's visual identity number index (FactionIdentity
	//! .CreateVisualIdentity, generated/Identity/FactionIdentity.c:18), so head and body (skin) change together.
	//! A copy, not SetHead on the current one: the character's visual identity may be shared with other
	//! characters of the prefab (the locker's preview figure changed the player's own head that way).
	//! Server: SetIdentity replicates it (generated/Character/CharacterIdentityComponent.c:64); client: the local
	//! preview figure only.
	static bool Apply(IEntity character, Faction faction, int index)
	{
		if (!character || !faction || index < 0)
			return false;

		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		FactionIdentity factionIdentity = faction.GetFactionIdentity();
		if (!component || !factionIdentity)
			return false;

		Identity identity = component.GetIdentity();
		VisualIdentity visual = factionIdentity.CreateVisualIdentity(index);
		if (!identity || !visual)
			return false;

		identity.SetVisualIdentity(visual);
		component.SetIdentity(identity);
		component.CommitChanges();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player picked a face at a locker (QM_PlayerController.QM_RequestFace)
	static void Choose_S(int playerId, IEntity locker, string head)
	{
		if (!QM_Config.Get().m_bLockerFaceChoice)
		{
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: locker.faceChoice is off", playerId));
			return;
		}

		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!character || !locker || vector.Distance(character.GetOrigin(), locker.GetOrigin()) > QM_LockerDialog.REACH_M + 2)
		{
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: no character or not at a locker (locker found %2)", playerId, locker != null));
			return;
		}

		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		array<ResourceName> heads = {};
		array<int> indices = {};
		GetFaces(faction, heads, indices);
		int index = heads.Find(head);
		if (index < 0)
		{
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: %2 is not a face of %3", playerId, head, QM_FactionKey(faction)));
			return;
		}

		if (!Apply(character, faction, indices[index]))
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: the character has no identity to change", playerId));

		string identity = KeyOf(playerId);
		if (identity.IsEmpty())
		{
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: no identity ID or name, the face is not kept", playerId));
			return;
		}

		Ensure();
		s_mFaces.Set(identity + "|" + faction.GetFactionKey(), heads[index]);
		GetGame().GetCallqueue().Remove(Save);
		GetGame().GetCallqueue().CallLater(Save, SAVE_DELAY_MS);
		QM_Log.Info("Locker", "QM_Face_Chosen", string.Format("player %1 (%2): face %3", playerId, faction.GetFactionKey(), heads[index]));
	}

	//------------------------------------------------------------------------------------------------
	//! Server: after a spawn, the face the player chose for this faction
	static void ApplyAfterSpawn_S(int playerId, IEntity character)
	{
		if (!character || !QM_Config.Get().m_bLockerFaceChoice)
			return;

		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		string identity = KeyOf(playerId);
		if (!faction || identity.IsEmpty())
			return;

		Ensure();
		string head;
		if (!s_mFaces.Find(identity + "|" + faction.GetFactionKey(), head))
			return;

		array<ResourceName> heads = {};
		array<int> indices = {};
		GetFaces(faction, heads, indices);
		int index = heads.Find(head);
		if (index >= 0)
			Apply(character, faction, indices[index]);
	}

	//------------------------------------------------------------------------------------------------
	//! The player's Identity ID; without one (servers without the online backend, such as a LAN test server)
	//! "name:" and the player name, so the choice still survives a respawn and a reconnect with the same name
	protected static string KeyOf(int playerId)
	{
		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (!identity.IsEmpty())
			return identity;

		string name = GetGame().GetPlayerManager().GetPlayerName(playerId);
		if (name.IsEmpty())
			return string.Empty;

		return "name:" + name;
	}

	//------------------------------------------------------------------------------------------------
	protected static string QM_FactionKey(Faction faction)
	{
		if (!faction)
			return "-";

		return faction.GetFactionKey();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Ensure()
	{
		if (s_mFaces)
			return;

		s_mFaces = new map<string, string>();
		if (!FileIO.FileExists(FILE))
			return;

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(FILE))
		{
			QM_Log.Warn("Locker", "QM_Config_Invalid", "faces.json is not valid JSON, stored faces are ignored");
			return;
		}

		int count;
		if (!context.StartArray("faces", count))
			return;

		for (int i = 0; i < count; i++)
		{
			if (!context.StartObject())
				break;

			string id;
			string faction;
			string head;
			context.ReadValue("id", id);
			context.ReadValue("faction", faction);
			context.ReadValue("head", head);
			context.EndObject();
			if (!id.IsEmpty() && !faction.IsEmpty() && !head.IsEmpty())
				s_mFaces.Set(id + "|" + faction, head);
		}

		context.EndArray();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Save()
	{
		if (!s_mFaces || !QM_Paths.EnsureDirectory())
			return;

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);
		int count = s_mFaces.Count();
		context.StartArray("faces", count);
		foreach (string key, string head : s_mFaces)
		{
			int bar = key.IndexOf("|");
			context.StartObject();
			context.WriteValue("id", key.Substring(0, bar));
			context.WriteValue("faction", key.Substring(bar + 1, key.Length() - bar - 1));
			context.WriteValue("head", head);
			context.EndObject();
		}

		context.EndArray();
		if (!context.SaveToFile(FILE))
			QM_Log.Error("Locker", "QM_Config_Invalid", "cannot write " + FILE);
	}
}
