//! Player texts by string key (design: Logging, notifications and string keys).
//! The string table (#QM_... from translations/qm_strings.csv) wins; the English fallback here is only used
//! while a key is missing from the table, so a missing translation never shows a raw key.
class QM_Text
{
	//------------------------------------------------------------------------------------------------
	static string Get(string key, string p1 = string.Empty, string p2 = string.Empty)
	{
		// Parameters may be string table keys themselves (role names such as #AR-Role_Medic)
		p1 = TranslateParam(p1);
		p2 = TranslateParam(p2);

		string tableKey = "#" + key;
		string text = WidgetManager.Translate(tableKey, p1, p2);
		if (!text.IsEmpty() && text != tableKey && text != key)
			return text;

		return string.Format(Fallback(key), p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	//! "Bundeswehr (BWAR)": the faction's name in the game language with its key, because a mission can give two
	//! factions the same name (Ben's group server: US renamed to Bundeswehr next to the BWAR faction)
	static string FactionLabel(string key)
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return key;

		Faction faction = factionManager.GetFactionByKey(key);
		if (!faction)
			return key;

		string name = TranslateParam(faction.GetFactionName());
		if (name.IsEmpty() || name == key)
			return key;

		return name + " (" + key + ")";
	}

	//------------------------------------------------------------------------------------------------
	protected static string TranslateParam(string param)
	{
		if (param.IsEmpty() || param.Get(0) != "#")
			return param;

		return WidgetManager.Translate(param);
	}

	//------------------------------------------------------------------------------------------------
	protected static string Fallback(string key)
	{
		switch (key)
		{
			case "QM_Locker_Title": return "Quartermaster";
			case "QM_Arsenal_Removed": return "Removed: %1. Your role may not carry it.";
			case "QM_Arsenal_Blocked": return "Not allowed for your role: %1";
			case "QM_Arsenal_Max": return "%1: at most %2 for your role";
			case "QM_Notice_More": return "%1 and %2 more";
			case "QM_Arsenal_Filter": return "Filter: %1";
			case "QM_Arsenal_FilterButton": return "Filter";
			case "QM_Arsenal_FilterTitle": return "%1 · %2";
			case "QM_Arsenal_GameMaster": return "GM: Full QM Access";
			case "QM_Arsenal_GameMasterOn": return "Game Master: arsenal crates show all items";
			case "QM_Arsenal_GameMasterOff": return "Arsenal crates hide items by role again";
			case "QM_Filter_rifle": return "Rifles";
			case "QM_Filter_mg": return "Machine guns";
			case "QM_Filter_sniper": return "Sniper rifles";
			case "QM_Filter_launcher": return "Launchers";
			case "QM_Filter_pistol": return "Pistols";
			case "QM_Filter_ammo": return "Ammunition";
			case "QM_Filter_grenade": return "Grenades";
			case "QM_Filter_medical": return "Medical";
			case "QM_Filter_attachments": return "Attachments";
			case "QM_Filter_clothing": return "Clothing";
			case "QM_Filter_equipment": return "Equipment";
			case "QM_Locker_TakeName": return "Take loadout: %1";
			case "QM_Locker_TakeNameId": return "Take loadout: %1 (%2)";
			case "QM_Locker_CaptureName": return "Capture loadout";
			case "QM_Locker_Applied": return "Loadout equipped: %1";
			case "QM_Locker_RoleNow": return "Your role is now %1.";
			case "QM_Locker_OverwriteName": return "Overwrite loadout: %1 (%2)";
			case "QM_Locker_DeleteName": return "Delete loadout: %1 (%2)";
			case "QM_Loadout_Overwritten": return "Loadout overwritten: %1";
			case "QM_Loadout_Deleted": return "Loadout deleted: %1";
			case "QM_Locker_RoleFull": return "This loadout's role is full.";
			case "QM_Locker_RoleLocked": return "You keep your role until the server restarts.";
			case "QM_Locker_Cooldown": return "Please wait %1 seconds.";
			case "QM_Locker_NotFound": return "This loadout is no longer available.";
			case "QM_Locker_ApplyMismatch": return "Some items of the loadout could not be equipped.";
			case "QM_Locker_ApplyFailed": return "The loadout could not be equipped.";
			case "QM_Cost_NotEnoughSupplies": return "Not enough supplies: %1 needed, %2 available.";
			case "QM_Cost_NoStock": return "No supplies here: this locker is not in a base of your faction.";
			case "QM_Capture_Saved": return "Loadout saved: %1";
			case "QM_Capture_NotAllowed": return "You may not capture loadouts.";
			case "QM_Capture_Failed": return "Your gear could not be read.";
			case "QM_Capture_NameEmpty": return "The loadout needs a name.";
			case "QM_Capture_NotOffered": return "Saved, but this locker shows only %1 loadouts and this one is not among them. Ask your admin to sort out older loadouts.";
			case "QM_CaptureDialog_Title": return "Name the loadout";
			case "QM_CaptureDialog_Save": return "Save";
			case "QM_CaptureDialog_Cancel": return "Cancel";
			case "QM_Locker_CaptureBaseKitName": return "Save as base kit: %1";
			case "QM_BaseKit_Saved": return "Base kit saved for role %1.";
			case "QM_BaseKit_NoRole": return "You have no Quartermaster role. Pick one in the deploy menu.";
		}

		return key;
	}
}
