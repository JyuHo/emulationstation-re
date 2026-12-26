// What follows a change in the settings of the sound.
#include "guis/SettingsRowParts.h"

#include "AudioManager.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemData.h"
#include "views/ViewController.h"

namespace
{
	void followMusic()
	{
		if (Settings::getInstance()->getBool("audio.bgmusic"))
			AudioManager::getInstance()->playRandomMusic();
		else
			AudioManager::getInstance()->stopMusic();
	}

	// The fastest power saver stops the sounds of the menus
	void followNavigationSounds()
	{
		if (!Settings::getInstance()->getBool("EnableSounds") || PowerSaver::getMode() != PowerSaver::INSTANT)
			return;
		Settings::getInstance()->setPowerSaverMode("default");
		PowerSaver::init();
	}
}   // namespace

void followSoundChange(EsRowAfter after)
{
	switch (after)
	{
	case EsRowAfter::Music:
		followMusic();
		break;
	case EsRowAfter::Playlist:
		AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme(), true);
		break;
	case EsRowAfter::PowerSaver:
		followNavigationSounds();
		break;
	default:
		break;
	}
}
