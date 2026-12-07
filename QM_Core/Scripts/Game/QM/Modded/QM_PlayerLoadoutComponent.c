//! Lets the server assign a deploy menu loadout itself (design: Loadout locker, locker.takeAssignsRole).
modded class SCR_PlayerLoadoutComponent
{
	//------------------------------------------------------------------------------------------------
	//! Server: assigns the loadout with this index as if the player had picked it in the deploy menu.
	//! Same steps as vanilla Rpc_RequestLoadout_S (SCR_PlayerLoadoutComponent.c:255-285): the faction and loadout
	//! manager checks (CanAssignLoadout_S, so QM role limit and role lock), the assignment, which updates the
	//! loadout manager's player counts (UpdatePlayerLoadout_S, SCR_LoadoutManager.c:202), and the owner response,
	//! which moves the selection in the deploy menu (RequestLoadoutResponse_O, :338).
	//! \return false if the checks refused the loadout
	bool QM_AssignLoadout_S(int loadoutIndex)
	{
		if (IsProxy())
			return false;

		if (!CanAssignLoadout_S(loadoutIndex) || !AssignLoadout_S(loadoutIndex))
			return false;

		SendRequestLoadoutResponse_S(loadoutIndex, true);
		return true;
	}
}
