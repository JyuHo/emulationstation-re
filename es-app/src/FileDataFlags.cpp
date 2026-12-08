#include "FileData.h"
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
#include "resources/TextureData.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

const bool FileData::getFavorite() const
{
	return getMetadata(MetaDataId::Favorite) == "true";
}

const bool FileData::getHidden() const
{
	return getMetadata(MetaDataId::Hidden) == "true";
}

const bool FileData::getKidGame() const
{
	auto data = getMetadata(MetaDataId::KidGame);
	return data != "false" && !data.empty();
}

const bool FileData::hasCheevos()
{
	if (Utils::String::toInteger(getMetadata(MetaDataId::CheevosId)) > 0)
		return getSourceFileData()->getSystem()->isCheevosSupported();

	return false;
}

const bool FileData::isLightGunGame()
{
	return MameNames::getInstance()->isLightgun(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_LIGHTGUN);
}

const bool FileData::isWheelGame()
{
	return MameNames::getInstance()->isWheel(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_WHEEL);
}

const bool FileData::isTrackballGame()
{
	return MameNames::getInstance()->isTrackball(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_TRACKBALL);
}

const bool FileData::isSpinnerGame()
{
	return MameNames::getInstance()->isSpinner(Utils::FileSystem::getStem(getPath()), mSystem->getName(), mSystem && mSystem->hasPlatformId(PlatformIds::ARCADE));
	// return Genres::genreExists(&getMetadata(), GENRE_SPINNER);
}

void FileData::detectLanguageAndRegion(bool overWrite)
{
	if (!overWrite && (!getMetadata(MetaDataId::Language).empty() || !getMetadata(MetaDataId::Region).empty()))
		return;

	if (getSystem()->isCollection() || getType() == FOLDER)
		return;

	auto info = LangInfo::parse(getSourceFileData()->getPath(), getSourceFileData()->getSystem());
	if (info.languages.size() > 0)
		mMetadata.set(MetaDataId::Language, info.getLanguageString());
	if (!info.region.empty())
		mMetadata.set(MetaDataId::Region, info.region);
}
