//! QM fields in the mission header (design: Configuration, mission header). Only flat fields, because
//! subconfigs created in the server config lose their defaults (T184217). Read on the server through
//! SCR_MissionHeader.Cast(GetGame().GetMissionHeader()), as vanilla does (SCR_FactionManager.c:365).
modded class SCR_MissionHeader
{
	[Attribute("", UIWidgets.EditBox, "QM: comma-separated entity names of the spawn points allowed for respawns; overrides spawn.respawnPoints in quartermaster.json")]
	string m_sQM_RespawnPoints;
}
