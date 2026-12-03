//! Owner messages between the server and one player (design: Architecture, messages).
//! Same pattern as other production mods: RplRpc methods on a modded SCR_PlayerController, which every player has.
//! On a listen host or in single player the authority is also the owner; then the call is made directly.
modded class SCR_PlayerController
{
	//------------------------------------------------------------------------------------------------
	//! \return true if this controller belongs to the local player on the authority (host or single player)
	protected bool QM_IsLocalOnAuthority()
	{
		return QM_Authority.IsAuthority() && GetPlayerId() == SCR_PlayerController.GetLocalPlayerId();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: shows a player text by key on this player's screen
	void QM_Notify(string key, string p1 = string.Empty, string p2 = string.Empty)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Notify(key, p1, p2);
		else
			Rpc(QM_RpcDo_Notify, key, p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Notify(string key, string p1, string p2)
	{
		QM_ClientState.OnNotify(key, p1, p2);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: asks the server for the loadouts this player may take
	void QM_RequestOffer()
	{
		if (QM_Authority.IsAuthority())
			QM_RpcAsk_Offer();
		else
			Rpc(QM_RpcAsk_Offer);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void QM_RpcAsk_Offer()
	{
		QM_LockerService.SendOffer(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: sends the offer (names separated by line breaks), the remaining cooldown, the capture right and
	//! the name of the player's QM role (empty: none)
	void QM_SendOffer(string names, int cooldownLeftSec, bool canCapture, string roleName)
	{
		if (QM_IsLocalOnAuthority())
			QM_RpcDo_Offer(names, cooldownLeftSec, canCapture, roleName);
		else
			Rpc(QM_RpcDo_Offer, names, cooldownLeftSec, canCapture, roleName);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void QM_RpcDo_Offer(string names, int cooldownLeftSec, bool canCapture, string roleName)
	{
		QM_ClientState.SetOffer(names, cooldownLeftSec, canCapture, roleName);
	}
}
