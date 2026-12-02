//! Player texts by string key (design: Logging, notifications and string keys).
//! The string table (#QM_... from translations/qm_strings.csv) wins; the English fallback here is only used
//! while a key is missing from the table, so a missing translation never shows a raw key.
class QM_Text
{
	//------------------------------------------------------------------------------------------------
	static string Get(string key, string p1 = string.Empty, string p2 = string.Empty)
	{
		string tableKey = "#" + key;
		string text = WidgetManager.Translate(tableKey, p1, p2);
		if (!text.IsEmpty() && text != tableKey && text != key)
			return text;

		return string.Format(Fallback(key), p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	protected static string Fallback(string key)
	{
		switch (key)
		{
			case "QM_Locker_Title": return "Quartermaster";
			case "QM_Locker_TakeName": return "Take loadout: %1";
			case "QM_Locker_CaptureName": return "Capture loadout";
			case "QM_Locker_Applied": return "Loadout equipped: %1";
			case "QM_Locker_Cooldown": return "Please wait %1 seconds.";
			case "QM_Locker_NotFound": return "This loadout is no longer available.";
			case "QM_Locker_ApplyMismatch": return "Some items of the loadout could not be equipped.";
			case "QM_Locker_ApplyFailed": return "The loadout could not be equipped.";
			case "QM_Cost_NotEnoughSupplies": return "Not enough supplies: %1 needed, %2 available.";
			case "QM_Cost_NoStock": return "No supplies here: this locker is not in a base of your faction.";
			case "QM_Capture_Saved": return "Loadout saved: %1";
			case "QM_Capture_NotAllowed": return "You may not capture loadouts.";
			case "QM_Capture_Failed": return "Your gear could not be read.";
		}

		return key;
	}
}
