//! Retunes a player's radio to the group frequencies (design: Groups and radio). Vanilla tunes only at spawn and only
//! channel 1 (SCR_GroupsManagerComponent.TunePlayersFrequency, SCR_GroupsManagerComponent.c:1692, registered at 1761).
//! A QM base kit or locker loadout can replace the radio, and a living player can change group, so QM tunes again
//! after every applied loadout and after every group join (radio.retuneAfterLoadout). Server only.
class QM_Radio
{
	protected static bool s_bListening;

	//------------------------------------------------------------------------------------------------
	//! Server, at game start: listens for group joins (SCR_AIGroup.GetOnPlayerAdded, SCR_AIGroup.c:1079,
	//! raised for every group, so it also covers group mods that use vanilla groups)
	static void Init()
	{
		if (s_bListening || !QM_Config.Get().m_bRadioRetuneAfterLoadout)
			return;

		SCR_AIGroup.GetOnPlayerAdded().Insert(OnPlayerJoinedGroup);
		s_bListening = true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnPlayerJoinedGroup(SCR_AIGroup group, int playerId)
	{
		if (!QM_Authority.IsAuthority() || !group)
			return;

		// The event comes before the player controller stores the new group ID
		// (SCR_PlayerControllerGroupComponent.c:953 then 958), so use the group the event names
		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (character)
			Retune(character, playerId, "group change", group);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: after QM applied a base kit or locker loadout
	static void RetuneAfterLoadout(IEntity character, int playerId)
	{
		if (character && playerId > 0 && QM_Config.Get().m_bRadioRetuneAfterLoadout)
			Retune(character, playerId, "loadout");
	}

	//------------------------------------------------------------------------------------------------
	//! Puts channel 1, 2, ... on the group's frequencies, as many as the group lists and the radio has.
	//! A vanilla group has one frequency (SCR_AIGroup.GetRadioFrequency, line 1594); a group provider such as QM
	//! Muster lists more (QM_GroupProvider.GetFrequencies).
	//! \param group the player's group; null: looked up through the groups manager
	static void Retune(notnull IEntity character, int playerId, string reason, SCR_AIGroup group = null)
	{
		if (!group)
		{
			SCR_GroupsManagerComponent groups = SCR_GroupsManagerComponent.GetInstance();
			if (groups)
				group = groups.GetPlayerGroup(playerId);
		}

		if (!group)
			return;

		array<int> frequencies = {};
		QM_GroupProvider provider = QM_SourceRegistry.GetGroups();
		if (provider)
			provider.GetFrequencies(group, frequencies);
		else if (group.GetRadioFrequency() > 0)
			frequencies.Insert(group.GetRadioFrequency());

		if (frequencies.IsEmpty())
			return;

		BaseRadioComponent radio = FindRadio(character);
		if (!radio)
			return;

		int channels = Math.Min(frequencies.Count(), radio.TransceiversCount());
		string tuned;
		for (int i = 0; i < channels; i++)
		{
			BaseTransceiver transceiver = radio.GetTransceiver(i);
			if (!transceiver)
				continue;

			int frequency = frequencies[i];
			if (frequency < transceiver.GetMinFrequency() || frequency > transceiver.GetMaxFrequency())
			{
				QM_Log.Warn("Radio", "QM_Radio_OutOfRange", string.Format("player %1, channel %2: %3 kHz is outside the radio's range (%4-%5 kHz)", playerId, i + 1, frequency, transceiver.GetMinFrequency(), transceiver.GetMaxFrequency()));
				continue;
			}

			if (transceiver.GetFrequency() == frequency)
				continue;

			transceiver.SetFrequency(frequency);
			tuned += string.Format(" ch%1=%2", i + 1, frequency);
		}

		if (!tuned.IsEmpty())
			QM_Log.Info("Radio", "QM_Radio_Retuned", string.Format("player %1 after %2 (group %3):%4", playerId, reason, group.GetGroupID(), tuned));
	}

	//------------------------------------------------------------------------------------------------
	//! The radio the character carries as a gadget, found like vanilla (SCR_GroupsManagerComponent.c:1698-1706)
	protected static BaseRadioComponent FindRadio(notnull IEntity character)
	{
		SCR_GadgetManagerComponent gadgets = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!gadgets)
			return null;

		IEntity radio = gadgets.GetGadgetByType(EGadgetType.RADIO);
		if (!radio)
			return null;

		return BaseRadioComponent.Cast(radio.FindComponent(BaseRadioComponent));
	}
}
