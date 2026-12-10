//! Server files live in $profile:Quartermaster/ and never leave the server (design: Data files and schemas).
class QM_Paths
{
	static const string DIRECTORY = "$profile:Quartermaster";
	static const string CONFIG = "$profile:Quartermaster/quartermaster.json";
	//! Name before 1.9.0, read when quartermaster.json is missing: "config.json" was mistaken for the server's config
	static const string CONFIG_OLD = "$profile:Quartermaster/config.json";
	static const string LOADOUTS = "$profile:Quartermaster/loadouts.json";
	static const string ROLES = "$profile:Quartermaster/roles.json";
	static const string WHITELIST = "$profile:Quartermaster/whitelist.json";
	//! Rules of the arsenal browser in the Game Master (QM_ArsenalBrowser), written by QM only
	static const string ARSENAL = "$profile:Quartermaster/arsenal.json";

	//------------------------------------------------------------------------------------------------
	//! \return true if the directory exists or was created
	static bool EnsureDirectory()
	{
		if (FileIO.FileExists(DIRECTORY))
			return true;

		return FileIO.MakeDirectory(DIRECTORY);
	}
}
