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
	static void GetFaces(Faction faction, notnull array<ResourceName> heads, array<ResourceName> bodies = null)
	{
		heads.Clear();
		if (bodies)
			bodies.Clear();

		if (!faction)
			return;

		FactionIdentity identity = faction.GetFactionIdentity();
		if (!identity)
			return;

		array<ref VisualIdentity> visuals = {};
		identity.GetVisualIdentities(visuals);
		foreach (VisualIdentity visual : visuals)
		{
			if (!visual)
				continue;

			ResourceName head = visual.GetHead();
			if (head.IsEmpty() || heads.Contains(head))
				continue;

			heads.Insert(head);
			if (bodies)
				bodies.Insert(visual.GetBody());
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
	//! Sets head and body on a character (server: replicated by CommitChanges as the vanilla camouflage head; client:
	//! the local preview figure). Body only if the faction's entry names one.
	static bool Apply(IEntity character, ResourceName head, ResourceName body)
	{
		CharacterIdentityComponent component;
		if (character)
			component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));

		VisualIdentity visual = GetVisual(character);
		if (!component || !visual || head.IsEmpty())
			return false;

		if (visual.GetHead() == head && (body.IsEmpty() || visual.GetBody() == body))
			return true;

		visual.SetHead(head);
		if (!body.IsEmpty())
			visual.SetBody(body);

		component.CommitChanges();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a player picked a face at a locker (QM_PlayerController.QM_RequestFace)
	static void Choose_S(int playerId, IEntity locker, string head)
	{
		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!character || !locker || vector.Distance(character.GetOrigin(), locker.GetOrigin()) > QM_LockerDialog.REACH_M + 2)
			return;

		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		array<ResourceName> heads = {};
		array<ResourceName> bodies = {};
		GetFaces(faction, heads, bodies);
		int index = heads.Find(head);
		if (index < 0)
		{
			QM_Log.Warn("Locker", "QM_Face_Refused", string.Format("player %1: %2 is not a face of %3", playerId, head, QM_FactionKey(faction)));
			return;
		}

		Apply(character, heads[index], bodies[index]);

		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (identity.IsEmpty())
			return;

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
		if (!character)
			return;

		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		string identity = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (!faction || identity.IsEmpty())
			return;

		Ensure();
		string head;
		if (!s_mFaces.Find(identity + "|" + faction.GetFactionKey(), head))
			return;

		array<ResourceName> heads = {};
		array<ResourceName> bodies = {};
		GetFaces(faction, heads, bodies);
		int index = heads.Find(head);
		if (index >= 0)
			Apply(character, heads[index], bodies[index]);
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
