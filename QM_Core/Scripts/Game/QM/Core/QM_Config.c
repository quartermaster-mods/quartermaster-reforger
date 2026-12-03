//! Server settings from $profile:Quartermaster/config.json (design: Configuration).
//! A missing file is written with the defaults; a missing key keeps its default; an invalid value is logged and ignored.
//! M2 reads the locker, cost and capture keys; later milestones add the rest of the table.
class QM_Config
{
	protected static ref QM_Config s_Instance;

	protected static const int VERSION = 1;

	//! auto or free in 9.0.0 (conflict, supplies and fixed from 9.1.0)
	string m_sCostMode = "auto";

	//! Wait time between two loadouts per player, in seconds
	int m_iLockerCooldownSec = 60;

	//! Slot actions per locker, at most 12
	int m_iLockerSlots = 12;

	//! Who may capture loadouts: admin, gm, both, or everyone (test servers only)
	string m_sCaptureAllowed = "admin";

	//! Role limits (roles.json "limit"): none, group or faction
	string m_sRoleLimitScope = "none";

	//! After the first spawn in a role the player keeps it until the server restarts
	bool m_bRoleLockAfterFirstChoice = true;

	//------------------------------------------------------------------------------------------------
	//! Server only. Loads the file on first use.
	static QM_Config Get()
	{
		if (!s_Instance)
		{
			s_Instance = new QM_Config();
			s_Instance.Load();
		}

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		if (!FileIO.FileExists(QM_Paths.CONFIG))
		{
			if (Save())
				QM_Log.Info("Config", "QM_Config_Created", QM_Paths.CONFIG);

			return;
		}

		JsonLoadContext context = new JsonLoadContext();
		if (!context.LoadFromFile(QM_Paths.CONFIG))
		{
			QM_Log.Error("Config", "QM_Config_Invalid", "config.json is not valid JSON, defaults are used");
			return;
		}

		int version;
		if (context.ReadValue("version", version) && version > VERSION)
		{
			QM_Log.Error("Config", "QM_Config_Invalid", string.Format("config.json version %1 is newer than this QM version (%2), defaults are used", version, VERSION));
			return;
		}

		string text;
		int number;

		if (context.StartObject("cost"))
		{
			if (context.ReadValue("mode", text))
			{
				text.ToLower();
				if (text == "auto" || text == "free")
					m_sCostMode = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("cost.mode '%1' is not supported in this version, using '%2'", text, m_sCostMode));
			}

			context.EndObject();
		}

		if (context.StartObject("locker"))
		{
			if (context.ReadValue("defaultCooldownSec", number))
				m_iLockerCooldownSec = Math.Max(0, number);

			if (context.ReadValue("slots", number))
				m_iLockerSlots = Math.ClampInt(number, 1, 12);

			context.EndObject();
		}

		if (context.StartObject("capture"))
		{
			if (context.ReadValue("allowed", text))
			{
				text.ToLower();
				if (text == "admin" || text == "gm" || text == "both" || text == "everyone")
					m_sCaptureAllowed = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("capture.allowed '%1' is unknown, using '%2'", text, m_sCaptureAllowed));
			}

			context.EndObject();
		}

		if (context.StartObject("roles"))
		{
			if (context.ReadValue("limitScope", text))
			{
				text.ToLower();
				if (text == "none" || text == "group" || text == "faction")
					m_sRoleLimitScope = text;
				else
					QM_Log.Warn("Config", "QM_Config_Invalid", string.Format("roles.limitScope '%1' is unknown, using '%2'", text, m_sRoleLimitScope));
			}

			bool flag;
			if (context.ReadValue("lockAfterFirstChoice", flag))
				m_bRoleLockAfterFirstChoice = flag;

			context.EndObject();
		}

		QM_Log.Info("Config", "QM_Config_Loaded", string.Format("cost.mode=%1, locker.defaultCooldownSec=%2, locker.slots=%3, capture.allowed=%4, roles.limitScope=%5, roles.lockAfterFirstChoice=%6", m_sCostMode, m_iLockerCooldownSec, m_iLockerSlots, m_sCaptureAllowed, m_sRoleLimitScope, m_bRoleLockAfterFirstChoice));
	}

	//------------------------------------------------------------------------------------------------
	protected bool Save()
	{
		if (!QM_Paths.EnsureDirectory())
		{
			QM_Log.Error("Config", "QM_Config_Invalid", "cannot create " + QM_Paths.DIRECTORY);
			return false;
		}

		PrettyJsonSaveContext context = new PrettyJsonSaveContext();
		context.SetIndent(" ", 2);
		context.WriteValue("version", VERSION);

		context.StartObject("cost");
		context.WriteValue("mode", m_sCostMode);
		context.EndObject();

		context.StartObject("locker");
		context.WriteValue("defaultCooldownSec", m_iLockerCooldownSec);
		context.WriteValue("slots", m_iLockerSlots);
		context.EndObject();

		context.StartObject("capture");
		context.WriteValue("allowed", m_sCaptureAllowed);
		context.EndObject();

		context.StartObject("roles");
		context.WriteValue("limitScope", m_sRoleLimitScope);
		context.WriteValue("lockAfterFirstChoice", m_bRoleLockAfterFirstChoice);
		context.EndObject();

		return context.SaveToFile(QM_Paths.CONFIG);
	}
}
