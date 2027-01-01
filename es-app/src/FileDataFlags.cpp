#include "FileData.h"
#include "es_rust.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"
#include "ControlCenter.h"
#include "GameLauncher.h"
#include "HotkeyExitWatcher.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Log.h"
#include "MameNames.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "Window.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include <assert.h>
#include "SystemConf.h"
#include "InputManager.h"
#include "scrapers/ThreadedScraper.h"
#include "Gamelist.h"
#include "ApiSystem.h"
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include "LangParser.h"
#include "resources/ResourceManager.h"
#include "RetroAchievements.h"
#include "SaveStateRepository.h"
#include "Genres.h"
#include "TextToSpeech.h"
#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "Paths.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

bool FileData::getFavorite() const
{
	return es_game_is_favorite(Utils::RustText::view(getMetadata(MetaDataId::Favorite)));
}

bool FileData::getHidden() const
{
	return es_game_is_hidden(Utils::RustText::view(getMetadata(MetaDataId::Hidden)));
}

bool FileData::getKidGame() const
{
	return es_game_is_kid_game(Utils::RustText::view(getMetadata(MetaDataId::KidGame)));
}

bool FileData::hasCheevos()
{
	if (es_game_has_cheevos(Utils::RustText::view(getMetadata(MetaDataId::CheevosId))))
		return getSourceFileData()->getSystem()->isCheevosSupported();

	return false;
}

bool FileData::isLightGunGame()
{
	return MameNames::getInstance()->isLightgun(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_LIGHTGUN);
}

bool FileData::isWheelGame()
{
	return MameNames::getInstance()->isWheel(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_WHEEL);
}

bool FileData::isTrackballGame()
{
	return MameNames::getInstance()->isTrackball(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_TRACKBALL);
}

bool FileData::isSpinnerGame()
{
	return MameNames::getInstance()->isSpinner(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_SPINNER);
}

void FileData::detectLanguageAndRegion(bool overWrite)
{
	SystemData* system = getSystem();
	if (system == nullptr || !es_language_should_detect(overWrite, mMetadata.fields(), system->isCollection(), getType() == FOLDER))
		return;

	auto info = LangInfo::parse(getSourceFileData()->getPath(), getSourceFileData()->getSystem());
	if (info.languages.size() > 0)
		mMetadata.set(MetaDataId::Language, info.getLanguageString());
	if (!info.region.empty())
		mMetadata.set(MetaDataId::Region, info.region);
}
