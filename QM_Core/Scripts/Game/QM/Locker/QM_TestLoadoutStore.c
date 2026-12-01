//! M1 prototype only: holds the last captured loadout string on the server.
//! Replaced in M2 by loadouts.json and QM_LoadoutStore.
class QM_TestLoadoutStore
{
	protected static string s_sLoadout;

	//------------------------------------------------------------------------------------------------
	static void Set(string loadout)
	{
		s_sLoadout = loadout;
	}

	//------------------------------------------------------------------------------------------------
	static string Get()
	{
		return s_sLoadout;
	}
}
