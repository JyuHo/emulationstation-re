// What follows a change of a value in the pages of the settings.
#include "guis/SettingsRow.h"

#include "AudioManager.h"
#include "FileData.h"
#include "InputConfig.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemData.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

namespace
{
	// Fewer images each second, and no video in the lists
	void followEcoMode()
	{
		const bool isEco = Settings::getInstance()->getBool("EcoMode");
		Settings::setFpsLimit(isEco ? 30 : 0);
		Settings::getInstance()->setBool("VideoPreviews", !isEco);
	}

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

// Most of the values are read when they are needed, and nothing follows
void followSettingsChange(EsRowAfter after)
{
	switch (after)
	{
	case EsRowAfter::VerticalSync:
		Renderer::setSwapInterval();
		break;
	case EsRowAfter::EcoMode:
		followEcoMode();
		break;
	case EsRowAfter::Buttons:
		InputConfig::AssignActionButtons();
		break;
	case EsRowAfter::Names:
		SystemData::resetSettings();
		FileData::resetSettings();
		break;
	case EsRowAfter::FileCache:
		Utils::FileSystem::FileSystemCache::reset();
		break;
	case EsRowAfter::Music:
		followMusic();
		break;
	case EsRowAfter::Playlist:
		AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme(), true);
		break;
	case EsRowAfter::PowerSaver:
		followNavigationSounds();
		break;
	case EsRowAfter::Delays:
		PowerSaver::updateTimeouts();
		break;
	case EsRowAfter::Nothing:
		break;
	}
}
