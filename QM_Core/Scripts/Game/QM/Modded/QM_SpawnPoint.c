//! Spawn rules on vanilla spawn points (design: Roles, spawn and restart). The client hides points the player
//! may not use (IsSpawnPointVisibleForPlayer, SCR_SpawnPoint.c:109, read by the deploy menu,
//! SCR_SpawnPointRequestUIComponent.c:157, and the map, SCR_MapUIElementContainer.c:59); the server refuses them
//! (CanReserveFor_S, SCR_SpawnPoint.c:195, called by SCR_SpawnPointSpawnHandlerComponent.c:73), so a forged
//! request fails as well. Subclasses that override CanReserveFor_S call super (SCR_PlayerSpawnPoint.c:194).
modded class SCR_SpawnPoint
{
	//------------------------------------------------------------------------------------------------
	override bool IsSpawnPointVisibleForPlayer(int pid)
	{
		if (!super.IsSpawnPointVisibleForPlayer(pid))
			return false;

		return QM_SpawnRules.IsAllowed(this, pid);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanReserveFor_S(int playerId, out SCR_ESpawnResult result = SCR_ESpawnResult.SPAWN_NOT_ALLOWED)
	{
		if (!super.CanReserveFor_S(playerId, result))
			return false;

		if (QM_SpawnRules.IsAllowed(this, playerId))
			return true;

		QM_SpawnService.LogRefused(this, playerId);
		result = SCR_ESpawnResult.NOT_ALLOWED_SPAWNPOINT_DISABLED;
		return false;
	}
}
