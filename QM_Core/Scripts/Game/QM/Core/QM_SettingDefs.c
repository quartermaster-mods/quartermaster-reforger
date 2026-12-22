//! One quartermaster.json setting: where it lives, its type, default, choices and range (review item 7, 22 December
//! 2026). QM_Config reads, checks, writes and logs every setting from these descriptions; the settings page takes the
//! choices from here.
class QM_SettingDef : Managed
{
	static const int TYPE_BOOL = 0;
	static const int TYPE_INT = 1;
	//! One of m_aChoices; read without regard to case, stored as the table spells it
	static const int TYPE_CHOICE = 2;
	//! Free text (provider IDs); empty keeps the current value
	static const int TYPE_TEXT = 3;

	static const string TRUE_TEXT = "true";
	static const string FALSE_TEXT = "false";

	//! "section.name", the key the page, the log and the strings use
	string m_sKey;
	string m_sSection;
	string m_sName;
	int m_iType;
	//! The default as stored text ("true"/"false" for switches)
	string m_sDefault;
	ref array<string> m_aChoices = {};
	int m_iMin;
	int m_iMax;

	//------------------------------------------------------------------------------------------------
	static string BoolText(bool value)
	{
		if (value)
			return TRUE_TEXT;

		return FALSE_TEXT;
	}

	//------------------------------------------------------------------------------------------------
	//! The choice the value names, case ignored, as the table spells it; empty if it names none
	string Canonical(string value)
	{
		string wanted = value;
		wanted.ToLower();
		foreach (string choice : m_aChoices)
		{
			string lower = choice;
			lower.ToLower();
			if (lower == wanted)
				return choice;
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	int Clamp(int value)
	{
		return Math.ClampInt(value, m_iMin, m_iMax);
	}

	//------------------------------------------------------------------------------------------------
	string ChoiceList()
	{
		return QM_Str.Join(m_aChoices, ", ");
	}
}

//------------------------------------------------------------------------------------------------
//! The table of quartermaster.json settings, in file order. Built on first use, not at script init (CLAUDE.md rule 3).
//! Lists (gm.rights, spawn points, camo sets) are not in the table; QM_Config reads and writes them by hand.
class QM_SettingDefs
{
	protected static ref array<ref QM_SettingDef> s_aDefs;
	protected static ref map<string, QM_SettingDef> s_mByKey;

	//------------------------------------------------------------------------------------------------
	protected static void Build()
	{
		s_aDefs = {};
		s_mByKey = new map<string, QM_SettingDef>();

		Choice("cost.mode", "auto", "auto free conflict supplies fixed");

		Int("locker.defaultCooldownSec", 60, 0, int.MAX);
		Int("locker.slots", 20, 1, QM_Config.LOCKER_SLOTS_MAX);
		Choice("locker.showLoadouts", "role", "role all");
		Bool("locker.rolelessSeeAll", true);
		Bool("locker.takeAssignsRole", false);
		Bool("locker.menu", false);
		Bool("locker.faceChoice", true);
		Bool("locker.strictApply", false);

		Choice("capture.allowed", "both", "admin gm both everyone");

		Choice("gm.settingsAccess", QM_Config.SETTINGS_ADMIN, "admin both none");

		Bool("roles.enabled", true);
		Choice("roles.limitScope", "none", "none group faction");
		Bool("roles.lockAfterFirstChoice", true);

		Choice("spawn.radioBackpack", "group", "off group faction");

		Text("sources.roles", QM_SourceRegistry.OWN);
		Text("sources.kits", QM_SourceRegistry.OWN);
		Text("sources.itemRules", QM_SourceRegistry.OWN);
		Text("sources.groups", QM_SourceRegistry.VANILLA);
		Choice("sources.itemRuleFallback", QM_Config.ITEM_RULE_FALLBACK_LOCK_ALL, "lockAll qm unfiltered");

		Bool("kits.withoutRoles", true);
		Bool("kits.map", true);
		Bool("kits.compass", true);
		Bool("kits.radio", true);

		Bool("camo.override", false);

		Bool("radio.retuneAfterLoadout", true);

		Choice("ui.playerListRoles", QM_Config.PLAYER_LIST_FACTION, "off faction all");

		Bool("deploy.roleOnMap", true);

		Choice("arsenal.guard", QM_Config.GUARD_REMOVE, "remove log off");
		Choice("arsenal.ammo", QM_Config.AMMO_FACTION, "role carried faction all");
		Bool("arsenal.guardPickups", false);
		Bool("arsenal.medicalKits", true);
		Bool("arsenal.compatBonItems", true);
		Bool("arsenal.preserveRoleOverrides", false);
		Bool("arsenal.sidearmForAll", false);
		Bool("arsenal.gmSeesAll", false);
		Choice("arsenal.enemyWeapons", QM_Config.ENEMY_ALLOW, "allow pickup block");
		Choice("arsenal.enemyClothing", QM_Config.ENEMY_ALLOW, "allow block");
	}

	//------------------------------------------------------------------------------------------------
	protected static QM_SettingDef Add(string key, int type, string defaultValue)
	{
		QM_SettingDef def = new QM_SettingDef();
		def.m_sKey = key;
		int dot = key.IndexOf(".");
		def.m_sSection = key.Substring(0, dot);
		def.m_sName = key.Substring(dot + 1, key.Length() - dot - 1);
		def.m_iType = type;
		def.m_sDefault = defaultValue;
		s_aDefs.Insert(def);
		s_mByKey.Set(key, def);
		return def;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Bool(string key, bool defaultValue)
	{
		Add(key, QM_SettingDef.TYPE_BOOL, QM_SettingDef.BoolText(defaultValue));
	}

	//------------------------------------------------------------------------------------------------
	protected static void Int(string key, int defaultValue, int min, int max)
	{
		QM_SettingDef def = Add(key, QM_SettingDef.TYPE_INT, defaultValue.ToString());
		def.m_iMin = min;
		def.m_iMax = max;
	}

	//------------------------------------------------------------------------------------------------
	//! \param choices the allowed values in button order, separated by spaces
	protected static void Choice(string key, string defaultValue, string choices)
	{
		QM_SettingDef def = Add(key, QM_SettingDef.TYPE_CHOICE, defaultValue);
		choices.Split(" ", def.m_aChoices, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Text(string key, string defaultValue)
	{
		Add(key, QM_SettingDef.TYPE_TEXT, defaultValue);
	}

	//------------------------------------------------------------------------------------------------
	static QM_SettingDef Find(string key)
	{
		if (!s_mByKey)
			Build();

		return s_mByKey.Get(key);
	}

	//------------------------------------------------------------------------------------------------
	static void GetAll(notnull array<QM_SettingDef> outDefs)
	{
		if (!s_aDefs)
			Build();

		outDefs.Clear();
		foreach (QM_SettingDef def : s_aDefs)
		{
			outDefs.Insert(def);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The sections in file order
	static void GetSections(notnull array<string> outSections)
	{
		if (!s_aDefs)
			Build();

		outSections.Clear();
		foreach (QM_SettingDef def : s_aDefs)
		{
			if (!outSections.Contains(def.m_sSection))
				outSections.Insert(def.m_sSection);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void GetSection(string section, notnull array<QM_SettingDef> outDefs)
	{
		if (!s_aDefs)
			Build();

		outDefs.Clear();
		foreach (QM_SettingDef def : s_aDefs)
		{
			if (def.m_sSection == section)
				outDefs.Insert(def);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The values a choice offers, in button order; empty for other settings
	static void GetChoices(string key, notnull array<string> outValues)
	{
		outValues.Clear();
		QM_SettingDef def = Find(key);
		if (def)
			outValues.Copy(def.m_aChoices);
	}
}
