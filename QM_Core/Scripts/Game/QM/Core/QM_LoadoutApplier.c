//! Captures and applies loadouts on the server (design: Loadout locker, "Applying a loadout"). Applies QM loadout
//! models (QM_LoadoutModel) through QM_LoadoutWriter, which works slot by slot over the current gear (same prefab
//! stays, different is replaced, unlisted slots are cleared), so there is no naked step. Capture still writes the
//! vanilla text of SCR_PlayerArsenalLoadout, which QM_LoadoutModel converts.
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

	//! Items the last lenient apply skipped
	protected static int s_iSkipped;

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
	//! Applies a vanilla loadout string (version 1). Converts it to the model first (QM_LoadoutModel.FromVanilla) and
	//! checks its faction as vanilla does in SCR_PlayerArsenalLoadout.OnLoadoutSpawned. Strict, as before.
	static bool Apply(notnull IEntity character, string loadout, out string report, int playerId = 0)
	{
		ResetResult();
		if (loadout.IsEmpty())
		{
			report = "no loadout stored";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		string factionKey;
		QM_LoadoutModel model = QM_LoadoutModel.FromVanilla(loadout, factionKey);
		if (!model)
		{
			report = "loadout string is not readable";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		return ApplyModel(character, model, factionKey, report, playerId, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Applies a loadout model to a character. Server only.
	//! \param factionKey the loadout's faction; the character must belong to it (empty: not checked)
	//! \param[out] report short description of the result for the log
	//! \param[in] playerId if set, the player is notified about skipped items and when the actual gear differs
	//! \param lenient skip items that cannot be put on (missing mod, no room) instead of failing; locker.strictApply
	//! \return true if the loadout was applied (lenient: perhaps with skipped items, GetSkippedCount)
	static bool ApplyModel(notnull IEntity character, QM_LoadoutModel model, string factionKey, out string report, int playerId = 0, bool lenient = false)
	{
		ResetResult();
		if (!QM_Authority.IsAuthority())
		{
			report = "not called on the server";
			return false;
		}

		if (!model || model.IsEmpty())
		{
			report = "no loadout stored";
			s_sReasonKey = "QM_Apply_Damaged";
			return false;
		}

		// Faction check, as vanilla does in SCR_PlayerArsenalLoadout.OnLoadoutSpawned (SCR_PlayerArsenalLoadout.c:124)
		if (!factionKey.IsEmpty())
		{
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
		}

		// QM's own loadouts are exempt from the inventory guard while they are applied (they were checked when saved)
		QM_InventoryGuard.Suspend(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character));
		EnsureStorageTypes();

		ResourceName capturedOn = model.m_Root.m_sPrefab;
		ResourceName currentPrefab = SCR_ResourceNameUtils.GetPrefabName(character);
		bool samePrefab = ToGuid(capturedOn) == ToGuid(currentPrefab);
		int itemCount = model.m_Root.CountItems() - 1;

		// Snapshot of the current gear: if a strict apply fails halfway, the old gear is put back
		QM_LoadoutModel snapshot;
		if (!lenient)
		{
			string vanillaText;
			snapshot = QM_LoadoutModel.Capture(character, vanillaText);
		}

		string failure;
		bool applied = QM_LoadoutWriter.Apply(character, model, failure, true, lenient);
		if (!applied)
			QM_LoadoutWriter.GetReason(s_sReasonKey, s_sReasonArg);

		bool restored;
		if (!applied && snapshot)
			restored = Restore(character, snapshot);

		s_bLastGearUnchanged = !applied && restored;

		array<string> skippedNames = {};
		array<ResourceName> skippedPrefabs = {};
		QM_LoadoutWriter.GetSkipped(skippedNames, skippedPrefabs);
		s_iSkipped = skippedNames.Count();

		// The model carries the labels of the captured character (ROLE_MEDIC etc.). Reset the instance labels,
		// so only the labels of the character prefab remain. From M3 on, the role sets them.
		ResetRoleLabels(character, playerId);

		report = string.Format("applied=%1, same character prefab=%2, items in loadout=%3", applied, samePrefab, itemCount);
		if (applied && !QM_LoadoutWriter.GetNotes().IsEmpty())
			report += ", moved:" + QM_LoadoutWriter.GetNotes();
		if (applied && s_iSkipped > 0)
		{
			report += string.Format(", skipped %1 (%2 items):", s_iSkipped, skippedPrefabs.Count());
			foreach (string skipped : skippedNames)
				report += " " + skipped + ";";
		}
		if (!applied)
			report += string.Format(", failed at %1, previous gear restored=%2", failure, restored);
		if (!samePrefab)
			report += string.Format(", captured on %1, applied on %2", QM_LoadoutModel.NameOf(capturedOn), QM_LoadoutModel.NameOf(currentPrefab));

		if (applied)
		{
			// Passed as text: the call queue keeps plain values, the caller's model may be gone in a second
			string skippedGuids;
			foreach (ResourceName skippedPrefab : skippedPrefabs)
				skippedGuids += ToGuid(skippedPrefab) + ",";

			GetGame().GetCallqueue().CallLater(VerifyResult, VERIFY_DELAY_MS, false, character, model.ToJson(), skippedGuids, playerId);
		}

		return applied;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ResetResult()
	{
		s_sReasonKey = "QM_Apply_Technical";
		s_sReasonArg = string.Empty;
		s_iSkipped = 0;
		// Refusals before QM_LoadoutWriter touches the character leave the gear as it was
		s_bLastGearUnchanged = true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return how many items (with what they hold) the last lenient apply skipped
	static int GetSkippedCount()
	{
		return s_iSkipped;
	}

	//------------------------------------------------------------------------------------------------
	//! \return after a failed Apply: true if the character wears exactly the previous gear (refused before anything
	//! was touched, or put back completely); false if the restore failed and parts of the new loadout may remain
	static bool WasGearUnchanged()
	{
		return s_bLastGearUnchanged;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts a snapshot taken by Capture back on the same character; lenient, so as much as possible comes back
	protected static bool Restore(notnull IEntity character, notnull QM_LoadoutModel snapshot)
	{
		string failure;
		bool restored = QM_LoadoutWriter.Apply(character, snapshot, failure, false, true);
		array<string> skipped = {};
		array<ResourceName> skippedPrefabs = {};
		QM_LoadoutWriter.GetSkipped(skipped, skippedPrefabs);
		if (!restored || !skipped.IsEmpty())
		{
			string missing;
			foreach (string name : skipped)
				missing += " " + name + ";";

			QM_Log.Error(AREA, "QM_Locker_ApplyFailed", "could not restore the previous gear completely: " + failure + missing);
			return false;
		}

		return true;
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
	//! Compares the item prefabs of the loadout with the gear the character actually carries and logs the difference
	//! (rule 9). Items a lenient apply skipped are not expected.
	protected static void VerifyResult(IEntity character, string modelJson, string skippedGuids, int playerId)
	{
		QM_LoadoutModel model = QM_LoadoutModel.FromJson(modelJson);
		if (!character || !model)
			return;

		// The loadout may have brought a new radio; by now its gadget is registered
		QM_Radio.RetuneAfterLoadout(character, playerId);

		array<ResourceName> targetPrefabs = {};
		model.GetPrefabs(targetPrefabs);
		string vanillaText;
		QM_LoadoutModel now = QM_LoadoutModel.Capture(character, vanillaText);
		array<ResourceName> actualPrefabs = {};
		if (now)
			now.GetPrefabs(actualPrefabs);

		// GUIDs; index 0 is the character itself
		array<string> target = {};
		array<string> actual = {};
		foreach (int t, ResourceName targetPrefab : targetPrefabs)
		{
			if (t > 0)
				target.Insert(ToGuid(targetPrefab));
		}

		foreach (int n, ResourceName actualPrefab : actualPrefabs)
		{
			if (n > 0)
				actual.Insert(ToGuid(actualPrefab));
		}

		array<string> skipped = {};
		skippedGuids.Split(",", skipped, true);
		foreach (string skippedGuid : skipped)
		{
			int at = target.Find(skippedGuid);
			if (at != -1)
				target.Remove(at);
		}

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

		// A skipped item leaves its place empty, and the container's own default content can sit there instead (Fsch,
		// 11 December 2026: GRS_Chest_Admin_Pouch_1_Coyote in the vest of PrSchütze where Kagwerks was saved). Up to as
		// many extras as items were skipped are expected: logged, no notice to the player.
		if (missing.IsEmpty() && !skipped.IsEmpty() && actual.Count() <= skipped.Count())
		{
			string extras;
			foreach (string extra : actual)
				extras += " " + QM_LoadoutModel.NameOf(QM_LoadoutModel.FullName(extra));

			QM_Log.Info(AREA, "QM_Locker_Applied", string.Format("target and actual state match (%1 items); in place of %2 skipped item(s) the character carries:%3", target.Count(), skipped.Count(), extras));
			return;
		}

		QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", string.Format("player %1: %2 missing, %3 extra", playerId, missing.Count(), actual.Count()));
		if (playerId > 0)
			QM_LockerService.Notify(playerId, "QM_Locker_ApplyMismatch");

		foreach (string prefab : missing)
		{
			QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", "missing " + QM_LoadoutModel.NameOf(QM_LoadoutModel.FullName(prefab)));
		}

		foreach (string prefab : actual)
		{
			QM_Log.Warn(AREA, "QM_Locker_ApplyMismatch", "extra " + QM_LoadoutModel.NameOf(QM_LoadoutModel.FullName(prefab)));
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
