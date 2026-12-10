//! Captures and applies loadout strings on the server (design: Loadout locker, "Applying a loadout").
//! Uses the vanilla format of SCR_PlayerArsenalLoadout: a JSON object with the faction key and "arsenalLoadout".
//! ApplyLoadoutString works slot by slot over the current gear (same prefab stays, different is replaced,
//! unlisted slots are cleared), so there is no naked step.
class QM_LoadoutApplier
{
	protected static const string AREA = "Locker";

	//! Delay before the target and actual state are compared, in milliseconds
	protected static const int VERIFY_DELAY_MS = 1000;

	//! Set by every Apply: false only if a failed apply may have left parts of the new loadout on the character
	protected static bool s_bLastGearUnchanged;

	//! Readable reason of the last failed Apply for the Game Master: QM string key and argument
	protected static string s_sReasonKey;
	protected static string s_sReasonArg;

	//------------------------------------------------------------------------------------------------
	static void GetReason(out string key, out string arg)
	{
		key = s_sReasonKey;
		arg = s_sReasonArg;
	}

	//------------------------------------------------------------------------------------------------
	//! Reading and applying only handle the storage types in ARSENALLOADOUT_COMPONENTS_TO_CHECK,
	//! which only SCR_ArsenalManagerComponent fills (SCR_ArsenalManagerComponent.c:1694). Fill it when no arsenal manager runs.
	static void EnsureStorageTypes()
	{
		if (!SCR_PlayerArsenalLoadout.ARSENALLOADOUT_COMPONENTS_TO_CHECK)
			SCR_ArsenalManagerComponent.GetArsenalLoadoutComponentsToCheck(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_COMPONENTS_TO_CHECK);
	}

	//------------------------------------------------------------------------------------------------
	//! \return the loadout string of the character's current gear, or an empty string on failure
	static string Capture(notnull IEntity character)
	{
		EnsureStorageTypes();

		string factionKey = SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTIONKEY_NONE;
		SCR_ChimeraCharacter chimera = SCR_ChimeraCharacter.Cast(character);
		if (chimera && chimera.GetFaction())
			factionKey = chimera.GetFaction().GetFactionKey();

		JsonSaveContext context = new JsonSaveContext();
		if (!context.WriteValue(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTION_KEY, factionKey))
			return string.Empty;

		if (!SCR_PlayerArsenalLoadout.ReadLoadoutString(character, context))
			return string.Empty;

		return context.SaveToString();
	}

	//------------------------------------------------------------------------------------------------
	//! Applies a loadout string to a character. Server only.
	//! \param[out] report short description of the result for the log
	//! \param[in] playerId if set, the player is notified when the actual gear differs from the loadout
	//! \return true if ApplyLoadoutString reported success
	static bool Apply(notnull IEntity character, string loadout, out string report, int playerId = 0)
	{
		s_sReasonKey = "QM_Apply_Technical";
		s_sReasonArg = string.Empty;
		// Refusals before QM_LoadoutWriter touches the character leave the gear as it was
		s_bLastGearUnchanged = true;

		if (!QM_Authority.IsAuthority())
		{
			report = "not called on the server";
			s_sReasonKey = "QM_Apply_Technical";
			return false;
		}

		if (loadout.IsEmpty())
		{
			report = "no loadout stored";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		// QM's own loadouts are exempt from the inventory guard while they are applied (they were checked when saved)
		QM_InventoryGuard.Suspend(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character));

		EnsureStorageTypes();

		// Character prefabs of the same faction can define the same storage in different prefabs, which changes
		// the storage ID vanilla matches by. Map the IDs to this character first; if a storage class is missing,
		// refuse before ApplyLoadoutString touches anything (it would stop halfway and leave the character half dressed).
		string problem;
		string remapped = RemapCharacterStorages(loadout, character, problem);
		if (remapped.IsEmpty())
		{
			report = "character not compatible: " + problem;
			s_sReasonKey = "QM_Apply_NotCompatible";
			return false;
		}

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromString(remapped))
		{
			report = "loadout string is not readable";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		// Faction check, as vanilla does in SCR_PlayerArsenalLoadout.OnLoadoutSpawned
		string factionKey;
		if (!context.ReadValue(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTION_KEY, factionKey))
		{
			report = "loadout string has no faction";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		SCR_ChimeraCharacter chimera = SCR_ChimeraCharacter.Cast(character);
		Faction faction;
		if (chimera)
			faction = chimera.GetFaction();

		if (!faction || faction.GetFactionKey() != factionKey)
		{
			report = string.Format("faction mismatch (loadout %1)", factionKey);
			s_sReasonKey = "QM_Apply_Faction";
			s_sReasonArg = factionKey;
			return false;
		}

		// Character prefab check: storages are matched by class name plus the GUID of the prefab that
		// defines them. M1 only reports a mismatch, so Gate 1 can test loadouts across character prefabs.
		array<string> target = {};
		ExtractPrefabs(loadout, target);
		string capturedOn;
		if (!target.IsEmpty())
			capturedOn = target[0];

		// The loadout string stores prefabs as bare GUIDs; compare GUID to GUID
		string currentPrefab = SCR_ResourceNameUtils.GetPrefabName(character);
		bool samePrefab = ToGuid(capturedOn) == ToGuid(currentPrefab);

		// Snapshot of the current gear: if the loadout fails halfway, the old gear is put back
		string snapshot = Capture(character);

		string failure;
		bool applied = QM_LoadoutWriter.Apply(character, context, failure, true);
		if (!applied)
			QM_LoadoutWriter.GetReason(s_sReasonKey, s_sReasonArg);
		bool restored;
		if (!applied && !snapshot.IsEmpty())
			restored = Restore(character, snapshot);

		s_bLastGearUnchanged = !applied && restored;

		// The string carries the labels of the captured character (ROLE_MEDIC etc.). Reset the instance labels,
		// so only the labels of the character prefab remain. From M3 on, the role sets them.
		ResetRoleLabels(character, playerId);

		report = string.Format("applied=%1, same character prefab=%2, items in loadout=%3", applied, samePrefab, target.Count() - 1);
		if (applied && !QM_LoadoutWriter.GetNotes().IsEmpty())
			report += ", moved:" + QM_LoadoutWriter.GetNotes();
		if (!applied)
			report += string.Format(", failed at %1, previous gear restored=%2", failure, restored);
		if (!samePrefab)
			report += string.Format(", captured on %1, applied on %2", capturedOn, currentPrefab);

		if (applied)
			GetGame().GetCallqueue().CallLater(VerifyResult, VERIFY_DELAY_MS, false, character, loadout, playerId);

		return applied;
	}

	//------------------------------------------------------------------------------------------------
	//! \return after a failed Apply: true if the character wears exactly the previous gear (refused before anything
	//! was touched, or put back completely); false if the restore failed and parts of the new loadout may remain
	static bool WasGearUnchanged()
	{
		return s_bLastGearUnchanged;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a snapshot taken by Capture back on the same character
	protected static bool Restore(notnull IEntity character, string snapshot)
	{
		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromString(snapshot))
			return false;

		string factionKey;
		context.ReadValue(SCR_PlayerArsenalLoadout.ARSENALLOADOUT_FACTION_KEY, factionKey);

		string failure;
		bool restored = QM_LoadoutWriter.Apply(character, context, failure);
		if (!restored)
			QM_Log.Error(AREA, "QM_Locker_ApplyFailed", "could not restore the previous gear: " + failure);

		return restored;
	}

	//------------------------------------------------------------------------------------------------
	//! Storage ID as vanilla builds it: class name plus the GUID of the prefab that defines the component
	//! (SCR_PlayerArsenalLoadout.GetComponentIdentifier, SCR_PlayerArsenalLoadout.c:375)
	static string GetStorageId(notnull IEntity owner, notnull BaseInventoryStorageComponent storage)
	{
		BaseContainer source = storage.GetComponentSource(owner);
		if (!source)
			return storage.ClassName();

		return storage.ClassName() + ":" + SCR_ResourceNameUtils.GetPrefabGUID(source.GetResourceName());
	}

	//------------------------------------------------------------------------------------------------
	//! Rewrites the character-level storage IDs of a loadout string to the IDs of the target character,
	//! matched by class name (in order when a class occurs more than once).
	//! \param[out] problem the reason when the loadout does not fit
	//! \return the rewritten string, or empty if a storage class of the loadout is missing on the target
	static string RemapCharacterStorages(string loadout, notnull IEntity target, out string problem)
	{
		// Target storages that loadouts read and write (same filter as SCR_PlayerArsenalLoadout.ShouldSaveStorage)
		set<BaseInventoryStorageComponent> candidates = new set<BaseInventoryStorageComponent>();
		SCR_PlayerArsenalLoadout.FindStorageComponents(target, candidates);

		array<string> targetIds = {};
		foreach (BaseInventoryStorageComponent candidate : candidates)
		{
			foreach (typename storageType : SCR_PlayerArsenalLoadout.ARSENALLOADOUT_COMPONENTS_TO_CHECK)
			{
				if (candidate.Type() == storageType)
				{
					targetIds.Insert(GetStorageId(target, candidate));
					break;
				}
			}
		}

		array<int> starts = {};
		array<int> lengths = {};
		FindCharacterStorageIds(loadout, starts, lengths);

		array<string> replacements = {};
		foreach (int i, int start : starts)
		{
			string id = loadout.Substring(start, lengths[i]);
			string className = ClassOfId(id);
			string match;
			foreach (int t, string targetId : targetIds)
			{
				if (ClassOfId(targetId) == className)
				{
					match = targetId;
					targetIds.Remove(t);
					break;
				}
			}

			if (match.IsEmpty())
			{
				problem = string.Format("the character has no storage of class %1", className);
				return string.Empty;
			}

			replacements.Insert(match);
		}

		// Replace from the end, so earlier positions stay valid
		string result = loadout;
		for (int i = starts.Count() - 1; i >= 0; i--)
		{
			int start = starts[i];
			int end = start + lengths[i];
			result = QM_Str.Slice(result, 0, start) + replacements[i] + QM_Str.Tail(result, end);
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static string ClassOfId(string id)
	{
		int colon = id.IndexOf(":");
		if (colon < 0)
			return id;

		return id.Substring(0, colon);
	}

	//------------------------------------------------------------------------------------------------
	//! Finds the values of the "id" keys of the character's own storages: objects at brace depth 3
	//! (root {, "arsenalLoadout" {, "storages" [ { ). Item storages sit deeper (slots { "n" { storages [ { ).
	protected static void FindCharacterStorageIds(string loadout, notnull array<int> starts, notnull array<int> lengths)
	{
		const string KEY = "\"id\":\"";
		int depth = 0;
		bool inString = false;
		bool escaped = false;
		int count = loadout.Length();
		for (int i = 0; i < count; i++)
		{
			string c = loadout.Get(i);
			if (inString)
			{
				if (escaped)
					escaped = false;
				else if (c == "\\")
					escaped = true;
				else if (c == "\"")
					inString = false;

				continue;
			}

			if (c == "\"")
			{
				if (depth == 3 && i + KEY.Length() <= count && loadout.Substring(i, KEY.Length()) == KEY)
				{
					int valueStart = i + KEY.Length();
					int valueEnd = loadout.IndexOfFrom(valueStart, "\"");
					if (valueEnd > valueStart)
					{
						starts.Insert(valueStart);
						lengths.Insert(valueEnd - valueStart);
					}
				}

				inString = true;
			}
			else if (c == "{")
			{
				depth++;
			}
			else if (c == "}")
			{
				depth--;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "{61DA6CADADBEFF80}Prefabs/..." and "61DA6CADADBEFF80" both become "61DA6CADADBEFF80"
	static string ToGuid(string prefab)
	{
		if (prefab.IndexOf("{") == 0 && prefab.Length() >= 18)
			return prefab.Substring(1, 16);

		return prefab;
	}

	//------------------------------------------------------------------------------------------------
	//! A loadout string carries the labels of the character it was captured from; the player keeps the
	//! labels of the own role instead (design: roles.json, vanillaRole)
	protected static void ResetRoleLabels(notnull IEntity character, int playerId)
	{
		QM_Role role;
		if (playerId > 0)
			role = QM_RoleService.GetRole(playerId);

		QM_BaseKit.SetRoleLabels(character, role);
	}

	//------------------------------------------------------------------------------------------------
	//! Compares the item prefabs of the loadout with the gear the character actually carries and logs the difference.
	protected static void VerifyResult(IEntity character, string loadout, int playerId)
	{
		if (!character)
			return;

		// The loadout may have brought a new radio; by now its gadget is registered
		QM_Radio.RetuneAfterLoadout(character, playerId);

		array<string> target = {};
		array<string> actual = {};
		ExtractPrefabs(loadout, target);
		ExtractPrefabs(Capture(character), actual);

		// Index 0 is the character itself
		if (!target.IsEmpty())
			target.Remove(0);

		if (!actual.IsEmpty())
			actual.Remove(0);

		array<string> missing = {};
		foreach (string prefab : target)
		{
			int index = actual.Find(prefab);
			if (index == -1)
				missing.Insert(prefab);
			else
				actual.Remove(index);
		}

		// What is left in actual was not part of the loadout
		if (missing.IsEmpty() && actual.IsEmpty())
		{
			QM_Log.Info(AREA, "QM_Locker_Applied", string.Format("target and actual state match (%1 items)", target.Count()));
			return;
		}

		QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", string.Format("player %1: %2 missing, %3 extra", playerId, missing.Count(), actual.Count()));
		if (playerId > 0)
			QM_LockerService.Notify(playerId, "QM_Locker_ApplyMismatch");

		foreach (string prefab : missing)
		{
			QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", "missing " + prefab);
		}

		foreach (string prefab : actual)
		{
			QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", "extra " + prefab);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Collects the values of all "prefab" keys in a loadout string, in order, as bare GUIDs. Index 0 is the
	//! character prefab. The game writes bare GUIDs, Workbench full resource names ("{GUID}Prefabs/..."), so a
	//! string captured in Workbench compares equal to the same gear captured on a server.
	static void ExtractPrefabs(string loadout, notnull array<string> prefabs)
	{
		const string KEY = "\"prefab\"";
		int position = 0;
		while (true)
		{
			int keyAt = loadout.IndexOfFrom(position, KEY);
			if (keyAt < 0)
				return;

			int colonAt = loadout.IndexOfFrom(keyAt + KEY.Length(), ":");
			if (colonAt < 0)
				return;

			int openAt = loadout.IndexOfFrom(colonAt + 1, "\"");
			if (openAt < 0)
				return;

			int closeAt = loadout.IndexOfFrom(openAt + 1, "\"");
			if (closeAt < 0)
				return;

			prefabs.Insert(ToGuid(loadout.Substring(openAt + 1, closeAt - openAt - 1)));
			position = closeAt + 1;
		}
	}
}
