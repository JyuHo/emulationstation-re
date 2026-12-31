#include "VolumeControl.h"
#include "VolumeControlPulse.h"

#include "math/Misc.h"
#include "Log.h"
#include "Settings.h"
#include "es_rust_core_audio.h"
#include "utils/RustText.h"

#if defined(__linux__)
std::string VolumeControl::mixerName = "Master";    // NOLINT
std::string VolumeControl::mixerCard = "default";   // NOLINT
#endif

std::weak_ptr<VolumeControl> VolumeControl::sInstance;

VolumeControl::VolumeControl()
    : mixerIndex(0)
#if defined(__linux__)
      ,
      mixerHandle(nullptr), mixerElem(nullptr), mixerSelemId(nullptr), internalVolume(0)
#endif
{
	init();
}

VolumeControl::~VolumeControl()
{
#ifdef _ENABLE_PULSE_
	if (isPulseAudioReady())
		exitPulseAudio();
#endif

	deinit();
}

std::shared_ptr<VolumeControl>& VolumeControl::getInstance()
{
	// check if an VolumeControl instance is already created, if not create one
	static std::shared_ptr<VolumeControl> sharedInstance = sInstance.lock();
	if (sharedInstance == nullptr)
	{
		sharedInstance.reset(new VolumeControl);
		sInstance = sharedInstance;
	}
	return sharedInstance;
}

void VolumeControl::init()
{
	// initialize audio mixer interface
#if defined(__linux__)

#ifdef _ENABLE_PULSE_
	// Read initial volume from systemconf
	const std::string volume = SystemConf::getInstance()->get("audio.volume");
	setPulseAudioVolume(es_audio_initial_pulse_volume(Utils::RustText::view(volume)), false);
	return;
#endif

	// try to open mixer device
	if (mixerHandle == nullptr)
	{
		// Allow users to override the AudioCard and MixerName in es_settings.cfg
		const std::string audioCard = Settings::getInstance()->getString("AudioCard");
		std::string selected;
		es_audio_setting_override(Utils::RustText::view(mixerCard), Utils::RustText::view(audioCard), &selected, Utils::RustText::append);
		mixerCard = selected;

		const std::string audioDevice = Settings::getInstance()->getString("AudioDevice");
		es_audio_setting_override(Utils::RustText::view(mixerName), Utils::RustText::view(audioDevice), &selected, Utils::RustText::append);
		mixerName = selected;

		snd_mixer_selem_id_alloca(&mixerSelemId);
		// sets simple-mixer index and name
		snd_mixer_selem_id_set_index(mixerSelemId, mixerIndex);
		snd_mixer_selem_id_set_name(mixerSelemId, mixerName.c_str());
		// open mixer
		if (snd_mixer_open(&mixerHandle, 0) >= 0)
		{
			LOG(LogDebug) << "VolumeControl::init() - Opened ALSA mixer";
			if (snd_mixer_attach(mixerHandle, mixerCard.c_str()) >= 0)
			{
				LOG(LogDebug) << "VolumeControl::init() - Attached to default card";
				if (snd_mixer_selem_register(mixerHandle, NULL, NULL) >= 0)
				{
					LOG(LogDebug) << "VolumeControl::init() - Registered simple element class";
					if (snd_mixer_load(mixerHandle) >= 0)
					{
						LOG(LogDebug) << "VolumeControl::init() - Loaded mixer elements";
						mixerElem = snd_mixer_find_selem(mixerHandle, mixerSelemId);
						if (mixerElem != nullptr)
						{
							LOG(LogDebug) << "VolumeControl::init() - Mixer initialized";
						}
						else
						{
							LOG(LogInfo) << "VolumeControl::init() - Unable to find mixer " << mixerName << " -> Search for alternative mixer";

							snd_mixer_selem_id_t* mxid = nullptr;
							snd_mixer_selem_id_alloca(&mxid);

							for (snd_mixer_elem_t* mxe = snd_mixer_first_elem(mixerHandle); mxe != nullptr; mxe = snd_mixer_elem_next(mxe))
							{
								if (es_audio_mixer_control_usable(snd_mixer_selem_has_playback_volume(mxe) != 0, snd_mixer_selem_is_active(mxe) != 0))
								{
									snd_mixer_selem_get_id(mxe, mxid);
									mixerName = snd_mixer_selem_id_get_name(mxid);

									LOG(LogInfo) << "mixername : " << mixerName;

									snd_mixer_selem_id_set_name(mixerSelemId, mixerName.c_str());
									mixerElem = snd_mixer_find_selem(mixerHandle, mixerSelemId);
									if (mixerElem != nullptr)
									{
										LOG(LogDebug) << "VolumeControl::init() - Mixer initialized";
										break;
									}
									else
										LOG(LogDebug) << "VolumeControl::init() - Mixer not initialized";
								}
							}

							if (mixerElem == nullptr)
							{
								LOG(LogError) << "VolumeControl::init() - Failed to find mixer elements!";
								snd_mixer_close(mixerHandle);
								mixerHandle = nullptr;
							}
						}
					}
					else
					{
						LOG(LogError) << "VolumeControl::init() - Failed to load mixer elements!";
						snd_mixer_close(mixerHandle);
						mixerHandle = nullptr;
					}
				}
				else
				{
					LOG(LogError) << "VolumeControl::init() - Failed to register simple element class!";
					snd_mixer_close(mixerHandle);
					mixerHandle = nullptr;
				}
			}
			else
			{
				LOG(LogError) << "VolumeControl::init() - Failed to attach to default card!";
				snd_mixer_close(mixerHandle);
				mixerHandle = nullptr;
			}
		}
		else
		{
			LOG(LogError) << "VolumeControl::init() - Failed to open ALSA mixer!";
		}
	}
#endif
}

void VolumeControl::deinit()
{
	// deinitialize audio mixer interface
#if defined(__linux__)

#ifdef _ENABLE_PULSE_
	return;
#endif

	if (mixerHandle != nullptr)
	{
		snd_mixer_detach(mixerHandle, mixerCard.c_str());
		snd_mixer_free(mixerHandle);
		snd_mixer_close(mixerHandle);
		mixerHandle = nullptr;
		mixerElem = nullptr;
	}
#endif
}

int VolumeControl::getVolume() const
{
	int volume = 0;

#if defined(__linux__)

#ifdef _ENABLE_PULSE_
	return getPulseAudioVolume();
#endif

	if (mixerElem != nullptr)
	{
		if (mixerHandle != nullptr)
			snd_mixer_handle_events(mixerHandle);
		/*
		int mute_state;
		if (snd_mixer_selem_has_playback_switch(mixerElem))
		{
		    snd_mixer_selem_get_playback_switch(mixerElem, SND_MIXER_SCHN_UNKNOWN, &mute_state);
		    if (!mute_state) // system Muted
		        return 0;
		}
		*/
		// get volume range
		long minVolume;
		long maxVolume;
		if (snd_mixer_selem_get_playback_volume_range(mixerElem, &minVolume, &maxVolume) == 0)
		{
			// ok. now get volume
			long rawVolume;
			if (snd_mixer_selem_get_playback_volume(mixerElem, SND_MIXER_SCHN_MONO, &rawVolume) == 0)
			{
				// worked. bring into range 0-100
				volume = es_audio_alsa_percent(rawVolume, minVolume, maxVolume);
			}
			else
			{
				LOG(LogError) << "VolumeControl::getVolume() - Failed to get mixer volume!";
			}
		}
		else
		{
			LOG(LogError) << "VolumeControl::getVolume() - Failed to get volume range!";
		}
	}
#endif

	// clamp to 0-100 range
	volume = es_audio_clamp_volume(volume);

	return volume;
}

void VolumeControl::setVolume(int volume)
{
	// clamp to 0-100 range
	volume = es_audio_clamp_volume(volume);
	// store values in internal variables
	internalVolume = volume;
#if defined(__linux__)

#ifdef _ENABLE_PULSE_
	if (isPulseAudioReady())
	{
		setPulseAudioVolume(volume);
	}
	return;
#endif

	if (mixerElem != nullptr)
	{
		// get volume range
		long minVolume;
		long maxVolume;
		if (snd_mixer_selem_get_playback_volume_range(mixerElem, &minVolume, &maxVolume) == 0)
		{
			// ok. bring into minVolume-maxVolume range and set
			const long rawVolume = (long)es_audio_alsa_raw(volume, minVolume, maxVolume);
			if (snd_mixer_selem_set_playback_volume(mixerElem, SND_MIXER_SCHN_FRONT_LEFT, rawVolume) < 0 || snd_mixer_selem_set_playback_volume(mixerElem, SND_MIXER_SCHN_FRONT_RIGHT, rawVolume) < 0)
			{
				LOG(LogError) << "VolumeControl::getVolume() - Failed to set mixer volume!";
			}
		}
		else
		{
			LOG(LogError) << "VolumeControl::getVolume() - Failed to get volume range!";
		}
	}
#endif
}

bool VolumeControl::isAvailable()
{
#if defined(__linux__)

#ifdef _ENABLE_PULSE_
	return isPulseAudioReady();
#endif

	return mixerHandle != nullptr && mixerElem != nullptr;
#endif
}
