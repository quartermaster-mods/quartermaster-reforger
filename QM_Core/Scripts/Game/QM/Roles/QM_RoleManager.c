//! The role manager on the server (design: Role manager in the Game Master, 1.9.1). The Game Master's dialog
//! (QM_RoleManagerDialog) asks; the server changes a copy of roles.json (QM_RoleStore.LoadCopy), writes it (the first
//! write of a mission keeps roles.json.bak) and answers with the new list at once. Reloading the roles and rules and
//! sending them to every player waits until no change came for COMMIT_DELAY_MS, as in the arsenal browser.
//!
//! Answer of ACTION_LIST (and of every change): line 1 a notice ("" or "#StringKey|param"), line 2 "1" if roles.json is
//! the role source in charge (sources.roles), then one line per role in file order:
//! id|name|faction|limit|active|gmOnly|iconLabel|characterPrefab|whitelist|factionPrefabs|hasProfile
//! with factionPrefabs as "KEY=prefab;KEY=prefab" and booleans as 0/1. Names hold no | or line breaks (Validate).
class QM_RoleManager
{
	static const int ACTION_LIST = 0;
	//! arg: "id\nfield\nvalue"
	static const int ACTION_SET = 1;
	//! arg: "sourceId\nname"
	static const int ACTION_NEW = 2;
	//! arg: "id"
	static const int ACTION_DELETE = 3;
	//! arg: "id\nstep" (-1 up, 1 down)
	static const int ACTION_MOVE = 4;

	static const string FIELD_NAME = "name";
	static const string FIELD_FACTION = "faction";
	static const string FIELD_ICON = "icon";
	static const string FIELD_LIMIT = "limit";
	//! value: prefab for a faction role, "KEY=prefab" for a "*" role (factionPrefabs); an empty prefab: automatic
	static const string FIELD_SOLDIER = "soldier";
	static const string FIELD_GM_ONLY = "gmOnly";
	static const string FIELD_ACTIVE = "active";

	static const int MAX_LIMIT = 99;
	static const int MAX_NAME_LENGTH = 40;
	protected static const int MAX_ID_LENGTH = 32;
	protected static const int COMMIT_DELAY_MS = 1000;

	protected static bool s_bBackupWritten;
	protected static int s_iPendingChanges;
	//! Who changed last: gets the list again once the reload is done (hasProfile of a new role)
	protected static int s_iLastPlayerId;

	//------------------------------------------------------------------------------------------------
	//! Server: a request of the Game Master's dialog (QM_PlayerController.QM_RequestRoles)
	static void Handle_S(int playerId, int action, string arg)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return;

		if (!QM_Config.Get().MayUseSettings(playerId))
		{
			QM_Log.Warn("Roles", "QM_Gm_NotAllowed", string.Format("player %1 asked the role manager (action %2), gm.settingsAccess '%3' does not allow it", playerId, action, QM_Config.Get().m_sGmSettingsAccess));
			controller.QM_Notify("QM_Gm_NotAllowed");
			return;
		}

		QM_RoleStore store = QM_RoleStore.LoadCopy();
		if (!store)
		{
			controller.QM_SendRoles(ACTION_LIST, Encode(QM_RoleStore.Get(), "#QM_Roles_FileInvalid"));
			return;
		}

		if (action == ACTION_LIST)
		{
			controller.QM_SendRoles(ACTION_LIST, Encode(store, string.Empty));
			return;
		}

		array<string> parts = {};
		arg.Split("\n", parts, false);
		parts.Resize(3);
		string notice;
		string error;
		string removedWhitelist;
		string removedId;
		string newId;
		string sourceWhitelist;
		switch (action)
		{
			case ACTION_SET:
			{
				error = SetField(store, parts[0], parts[1], parts[2]);
				break;
			}

			case ACTION_NEW:
			{
				QM_Role source = store.Find(parts[0]);
				if (source)
					sourceWhitelist = source.m_sWhitelist;

				QM_Role made = AddCopy(store, parts[0], parts[1], error);
				if (made)
				{
					// A source without a profile of whitelist.json: the copy names the same (missing or empty) one
					if (QM_RuleStore.Get().FindProfile(sourceWhitelist))
						newId = made.m_sId;
					else
						made.m_sWhitelist = sourceWhitelist;

					notice = "#QM_Roles_Created|" + made.m_sName;
				}

				break;
			}

			case ACTION_DELETE:
			{
				QM_Role role = store.Find(parts[0]);
				if (role)
				{
					removedId = role.m_sId;
					removedWhitelist = role.m_sWhitelist;
				}

				error = Delete(store, parts[0]);
				break;
			}

			case ACTION_MOVE:
			{
				error = Move(store, parts[0], parts[1].ToInt());
				break;
			}

			default:
				return;
		}

		if (!error.IsEmpty())
		{
			QM_Log.Warn("Roles", "QM_Roles_Refused", string.Format("player %1, action %2 '%3': %4", playerId, action, arg, error));
			controller.QM_SendRoles(ACTION_LIST, Encode(store, "#QM_Roles_Refused|" + error));
			return;
		}

		if (!Write(store))
		{
			controller.QM_SendRoles(ACTION_LIST, Encode(QM_RoleStore.LoadCopy(), "#QM_Roles_WriteFailed"));
			return;
		}

		// Side effects in the other files, after roles.json is written
		if (!newId.IsEmpty() && !QM_ArsenalBrowser.Get().CopyProfile(sourceWhitelist, newId))
			QM_Log.Warn("Roles", "QM_Roles_WriteFailed", string.Format("arsenal.json not written: role %1 has no copy of profile %2", newId, sourceWhitelist));

		if (!removedId.IsEmpty())
		{
			int switchedOff = QM_LoadoutStore.Get().ForgetRole(removedId);
			if (!IsWhitelistUsed(store, removedWhitelist))
				QM_ArsenalBrowser.Get().RemoveProfile(removedWhitelist);

			notice = "#QM_Roles_Deleted|" + switchedOff.ToString();
			QM_Log.Info("Roles", "QM_Roles_Deleted", string.Format("role %1 deleted, %2 locker loadouts only for it switched off", removedId, switchedOff));
		}

		QM_Log.Info("Roles", "QM_Roles_Changed", string.Format("player %1 (%2): action %3 '%4'; roles.json written, roles and rules reload after %5 ms without a change",
			playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), action, arg, COMMIT_DELAY_MS));
		controller.QM_SendRoles(ACTION_LIST, Encode(store, notice));

		s_iLastPlayerId = playerId;
		s_iPendingChanges++;
		GetGame().GetCallqueue().Remove(Commit_S);
		GetGame().GetCallqueue().CallLater(Commit_S, COMMIT_DELAY_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: reads roles.json, arsenal.json, whitelist.json and loadouts.json again and sends roles and rules to
	//! every player (QM_ConfigReload.ApplyAll_S)
	protected static void Commit_S()
	{
		int start = System.GetTickCount();
		QM_RoleStore.ReloadFile();
		QM_ArsenalBrowser.ReloadFile();
		QM_RuleStore.ReloadFile();
		QM_LoadoutStore.ReloadFile();
		QM_ConfigReload.ApplyAll_S();
		QM_Log.Info("Roles", "QM_Roles_Applied", string.Format("%1 changes: roles and rules reloaded and sent to the players in %2 ms", s_iPendingChanges, System.GetTickCount() - start));
		s_iPendingChanges = 0;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(s_iLastPlayerId));
		if (controller)
			controller.QM_SendRoles(ACTION_LIST, Encode(QM_RoleStore.Get(), string.Empty));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool Write(notnull QM_RoleStore store)
	{
		if (!s_bBackupWritten && FileIO.FileExists(QM_Paths.ROLES))
		{
			string backup = QM_Paths.ROLES + ".bak";
			FileIO.DeleteFile(backup);
			FileIO.CopyFile(QM_Paths.ROLES, backup);
			s_bBackupWritten = true;
		}

		return store.Save();
	}

	//================================================================================================
	// Changes on a store (no files; the self-test uses them on a store of its own)
	//================================================================================================

	//------------------------------------------------------------------------------------------------
	//! \return an error text, empty if the field was set
	static string SetField(notnull QM_RoleStore store, string id, string field, string value)
	{
		QM_Role role = store.Find(id);
		if (!role)
			return "no role " + id;

		switch (field)
		{
			case FIELD_NAME:
			{
				string name = CleanName(value);
				if (name.IsEmpty())
					return "empty name";

				role.m_sName = name;
				return string.Empty;
			}

			case FIELD_FACTION:
			{
				if (value != QM_RoleStore.ANY_FACTION && (!GetGame().GetFactionManager() || !GetGame().GetFactionManager().GetFactionByKey(value)))
					return "no faction " + value;

				role.m_sFaction = value;
				return string.Empty;
			}

			case FIELD_ICON:
			{
				array<string> labels = {};
				GetIconLabels(labels);
				if (!labels.Contains(value))
					return "no role icon " + value;

				role.m_sIconLabel = value;
				return string.Empty;
			}

			case FIELD_LIMIT:
			{
				int limit = value.ToInt();
				if (limit < 0 || limit > MAX_LIMIT)
					return "limit out of range";

				role.m_iLimit = limit;
				return string.Empty;
			}

			case FIELD_SOLDIER:
			{
				string factionKey = role.m_sFaction;
				string prefab = value;
				int split = value.IndexOf("=");
				if (role.m_sFaction == QM_RoleStore.ANY_FACTION)
				{
					if (split < 1)
						return "a role for every faction needs FACTION=prefab";

					factionKey = value.Substring(0, split);
					prefab = value.Substring(split + 1, value.Length() - split - 1);
				}

				if (!prefab.IsEmpty() && !IsCharacterOf(prefab, factionKey))
					return "not a soldier of " + factionKey;

				if (role.m_sFaction == QM_RoleStore.ANY_FACTION)
				{
					if (prefab.IsEmpty())
						role.m_mFactionPrefabs.Remove(factionKey);
					else
						role.m_mFactionPrefabs.Set(factionKey, prefab);
				}
				else
				{
					role.m_sCharacterPrefab = prefab;
				}

				return string.Empty;
			}

			case FIELD_GM_ONLY:
			{
				role.m_bGmOnly = value == "1";
				return string.Empty;
			}

			case FIELD_ACTIVE:
			{
				role.m_bActive = value == "1";
				return string.Empty;
			}
		}

		return "unknown field " + field;
	}

	//------------------------------------------------------------------------------------------------
	//! A new role as a copy of sourceId, right after it (Ben, 10 December 2026). Its whitelist profile is its own ID;
	//! the caller makes that profile a copy of the source's (QM_ArsenalBrowser.CopyProfile). Aliases are copied so the
	//! role finds the same vanilla loadout for prefab and icon; a source name from a string table is kept as an alias
	//! for the same reason. \return the new role, null with outError set
	static QM_Role AddCopy(notnull QM_RoleStore store, string sourceId, string name, out string outError)
	{
		QM_Role source = store.Find(sourceId);
		if (!source)
		{
			outError = "no role " + sourceId;
			return null;
		}

		name = CleanName(name);
		if (name.IsEmpty())
			name = source.m_sName;

		QM_Role role = new QM_Role();
		role.m_sId = MakeUniqueId(store, name);
		role.m_sName = name;
		role.m_sFaction = source.m_sFaction;
		role.m_sWhitelist = role.m_sId;
		if (source.m_sWhitelist.IsEmpty())
			role.m_sWhitelist = string.Empty;
		role.m_iLimit = source.m_iLimit;
		role.m_sIconLabel = source.m_sIconLabel;
		role.m_sVanillaRole = source.m_sVanillaRole;
		role.m_sCharacterPrefab = source.m_sCharacterPrefab;
		role.m_bGmOnly = source.m_bGmOnly;
		role.m_aAliases.Copy(source.m_aAliases);
		if (source.m_sName.StartsWith("#") && source.m_sName != name && !role.m_aAliases.Contains(source.m_sName))
			role.m_aAliases.Insert(source.m_sName);

		foreach (string factionKey, ResourceName prefab : source.m_mFactionPrefabs)
			role.m_mFactionPrefabs.Set(factionKey, prefab);

		foreach (QM_BaseKitItem item : source.m_aBaseKitItems)
		{
			QM_BaseKitItem copy = new QM_BaseKitItem();
			copy.m_sFaction = item.m_sFaction;
			copy.m_sPrefab = item.m_sPrefab;
			copy.m_iCount = item.m_iCount;
			role.m_aBaseKitItems.Insert(copy);
		}

		foreach (QM_BaseKitEntry kit : source.m_aBaseKits)
		{
			QM_BaseKitEntry kitCopy = new QM_BaseKitEntry();
			kitCopy.m_sFaction = kit.m_sFaction;
			kitCopy.m_sCharacterPrefab = kit.m_sCharacterPrefab;
			kitCopy.m_sData = kit.m_sData;
			kitCopy.m_aQuickSlots.Copy(kit.m_aQuickSlots);
			role.m_aBaseKits.Insert(kitCopy);
		}

		array<ref QM_Role> roles = store.GetRoles();
		roles.InsertAt(role, roles.Find(source) + 1);
		return role;
	}

	//------------------------------------------------------------------------------------------------
	//! \return an error text, empty if the role was removed. The last role stays.
	static string Delete(notnull QM_RoleStore store, string id)
	{
		QM_Role role = store.Find(id);
		if (!role)
			return "no role " + id;

		array<ref QM_Role> roles = store.GetRoles();
		if (roles.Count() < 2)
			return "the last role cannot be deleted";

		roles.RemoveOrdered(roles.Find(role));
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Moves the role before the previous (step -1) or after the next role (step 1): the deploy menu's order
	static string Move(notnull QM_RoleStore store, string id, int step)
	{
		QM_Role role = store.Find(id);
		if (!role || (step != -1 && step != 1))
			return "no role " + id;

		array<ref QM_Role> roles = store.GetRoles();
		int index = roles.Find(role);
		int other = index + step;
		if (other < 0 || other >= roles.Count())
			return string.Empty;

		roles.SwapItems(index, other);
		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	static string Encode(QM_RoleStore store, string notice)
	{
		string own = "1";
		QM_RoleProvider provider = QM_SourceRegistry.GetRoles();
		if (provider && !QM_OwnRoleProvider.Cast(provider))
			own = "0";

		string text = notice + "\n" + own;
		if (!store)
			return text;

		QM_RuleStore rules = QM_RuleStore.Get();
		foreach (QM_Role role : store.GetRoles())
		{
			string prefabs;
			foreach (string factionKey, ResourceName prefab : role.m_mFactionPrefabs)
			{
				if (!prefabs.IsEmpty())
					prefabs += ";";

				prefabs += factionKey + "=" + prefab;
			}

			string characterPrefab = role.m_sCharacterPrefab;
			text += string.Format("\n%1|%2|%3|%4|%5|%6|%7|%8|%9", role.m_sId, role.m_sName, role.m_sFaction, role.m_iLimit, Bit(role.m_bActive), Bit(role.m_bGmOnly), role.m_sIconLabel, characterPrefab, role.m_sWhitelist);
			text += string.Format("|%1|%2", prefabs, Bit(rules.FindProfile(role.m_sWhitelist) != null));
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! The vanilla role labels a role icon can use (EEditableEntityLabel.c:40-49 and :104). A local list, no static table.
	static void GetIconLabels(notnull array<string> outLabels)
	{
		outLabels.Copy({"ROLE_LEADER", "ROLE_SCOUT", "ROLE_RIFLEMAN", "ROLE_MACHINEGUNNER", "ROLE_AMMOBEARER", "ROLE_GRENADIER", "ROLE_MEDIC", "ROLE_RADIOOPERATOR", "ROLE_SAPPER", "ROLE_ANTITANK", "ROLE_SHARPSHOOTER"});
	}

	//------------------------------------------------------------------------------------------------
	//! The soldiers a role of the faction can use: its character catalog (EEntityCatalogType.CHARACTER), sorted by path
	//! so server and clients number them alike
	static int GetCharacters(string factionKey, notnull array<ResourceName> outPrefabs)
	{
		outPrefabs.Clear();
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return 0;

		SCR_Faction faction = SCR_Faction.Cast(factionManager.GetFactionByKey(factionKey));
		if (!faction)
			return 0;

		SCR_EntityCatalog catalog = faction.GetFactionEntityCatalogOfType(EEntityCatalogType.CHARACTER, false);
		if (!catalog)
			return 0;

		array<SCR_EntityCatalogEntry> entries = {};
		catalog.GetEntityList(entries);
		array<string> paths = {};
		foreach (SCR_EntityCatalogEntry entry : entries)
		{
			string prefab = entry.GetPrefab();
			if (!prefab.IsEmpty() && !paths.Contains(prefab))
				paths.Insert(prefab);
		}

		paths.Sort();
		foreach (string path : paths)
			outPrefabs.Insert(path);

		return outPrefabs.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsCharacterOf(ResourceName prefab, string factionKey)
	{
		array<ResourceName> characters = {};
		GetCharacters(factionKey, characters);
		return characters.Contains(prefab);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsWhitelistUsed(notnull QM_RoleStore store, string whitelist)
	{
		foreach (QM_Role role : store.GetRoles())
		{
			if (role.m_sWhitelist == whitelist)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The name travels in the replicated role slot table, separated by | and line breaks (QM_RoleStore.Validate)
	static string CleanName(string name)
	{
		name.Replace("|", "/");
		name.Replace("\n", " ");
		name.Replace("\r", " ");
		name = name.Trim();
		if (name.Length() > MAX_NAME_LENGTH)
			name = name.Substring(0, MAX_NAME_LENGTH);

		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! a-z, 0-9, _ and - from the name (a string table key without its prefix), unique in the store
	static string MakeUniqueId(notnull QM_RoleStore store, string name)
	{
		string text = name;
		if (text.StartsWith("#AR-Role_"))
			text = text.Substring(9, text.Length() - 9);

		text.ToLower();
		string base;
		for (int i = 0; i < text.Length() && base.Length() < MAX_ID_LENGTH - 3; i++)
		{
			// ASCII: a-z 97-122, 0-9 48-57, _ 95, - 45, space 32
			int code = text.ToAscii(i);
			if ((code >= 97 && code <= 122) || (code >= 48 && code <= 57) || code == 95 || code == 45)
				base += text.Get(i);
			else if (code == 32 && !base.IsEmpty() && !base.EndsWith("_"))
				base += "_";
		}

		if (base.IsEmpty())
			base = "role";

		string id = base;
		int n = 2;
		while (store.Find(id))
		{
			id = string.Format("%1_%2", base, n);
			n++;
		}

		return id;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Bit(bool value)
	{
		if (value)
			return "1";

		return "0";
	}
}
