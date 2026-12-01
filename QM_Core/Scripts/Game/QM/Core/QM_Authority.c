//! Authority check used by all QM server code.
//! Same rule as vanilla: the game mode decides (SCR_BaseGameMode.c:372, "no RplComponent or master"),
//! used for example by SCR_ArsenalManagerComponent.SetPlayerArsenalLoadout (SCR_ArsenalManagerComponent.c:1366).
//! Replication.IsServer() is only the fallback without a game mode.
class QM_Authority
{
	//------------------------------------------------------------------------------------------------
	static bool IsAuthority()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			return gameMode.IsMaster();

		return Replication.IsServer();
	}
}
