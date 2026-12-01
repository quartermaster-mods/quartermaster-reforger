//! Log lines in the format "[QM][<level>][<area>] <key>: <message>" (design: Logging, notifications and string keys).
//! The key doubles as string key for player texts, so a log line can be matched to what a player saw.
class QM_Log
{
	//------------------------------------------------------------------------------------------------
	static void Info(string area, string key, string message)
	{
		Print(string.Format("[QM][info][%1] %2: %3", area, key, message), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	static void Warn(string area, string key, string message)
	{
		Print(string.Format("[QM][warn][%1] %2: %3", area, key, message), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	static void Error(string area, string key, string message)
	{
		Print(string.Format("[QM][error][%1] %2: %3", area, key, message), LogLevel.ERROR);
	}
}
