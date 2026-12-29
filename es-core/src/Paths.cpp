#include "Paths.h"

#include "es_rust_paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

Paths* Paths::_instance = nullptr;

static std::string homePath;
static std::string exePath;

using Utils::RustText::view;

void Paths::syncState() const
{
	EsPathsMirror mirror{};
	mirror.chosenRomsPath = view(mChosenRomsPath);
	mirror.rootPath = view(mRootPath);
	mirror.systemConfFilePath = view(mSystemConfFilePath);
	mirror.logPath = view(mLogPath);
	mirror.screenShotsPath = view(mScreenShotsPath);
	mirror.saveStatesPath = view(mSaveStatesPath);
	mirror.musicPath = view(mMusicPath);
	mirror.userMusicPath = view(mUserMusicPath);
	mirror.themesPath = view(mThemesPath);
	mirror.userThemesPath = view(mUserThemesPath);
	mirror.keyboardMappingsPath = view(mKeyboardMappingsPath);
	mirror.userKeyboardMappingsPath = view(mUserKeyboardMappingsPath);
	mirror.decorationsPath = view(mDecorationsPath);
	mirror.userDecorationsPath = view(mUserDecorationsPath);
	mirror.shadersPath = view(mShadersPath);
	mirror.userShadersPath = view(mUserShadersPath);
	mirror.videoFiltersPath = view(mVideoFiltersPath);
	mirror.userVideoFiltersPath = view(mUserVideoFiltersPath);
	mirror.retroachievementSounds = view(mRetroachivementSounds);
	mirror.userRetroachievementSounds = view(mUserRetroachivementSounds);
	mirror.emulationStationPath = view(mEmulationStationPath);
	mirror.timeZonesPath = view(mTimeZonesPath);
	mirror.kodiPath = view(mKodiPath);
	mirror.biosPath = view(mBiosPath);
	mirror.versionInfoPath = view(mVersionInfoPath);
	mirror.userManualPath = view(mUserManualPath);

	std::vector<EsText> absent;
	absent.reserve(mAbsentFolders.size());
	for (const std::string& folder : mAbsentFolders)
		absent.push_back(view(folder));
	mirror.absentFolders = { absent.data(), absent.size() };

	es_paths_sync(rustState(), &mirror);
}

void Paths::refreshMirrors()
{
	EsPaths* state = rustState();
	auto read = [state](EsPathsField field)
	{
		std::string value;
		es_paths_field(state, field, &value, Utils::RustText::append);
		return value;
	};
	auto readList = [state](EsPathsList list, std::vector<std::string>& values)
	{
		values.clear();
		es_paths_list(state, list, &values, Utils::RustText::addItem);
	};

	mConfigPath = read(ES_PATHS_CONFIG);
	mDataPath = read(ES_PATHS_DATA);
	mCachePath = read(ES_PATHS_CACHE);
	mStatePath = read(ES_PATHS_STATE);
	mRuntimePath = read(ES_PATHS_RUNTIME);
	mMediaPath = read(ES_PATHS_MEDIA);
	mEmulatorsPath = read(ES_PATHS_EMULATORS);
	mCoresPath = read(ES_PATHS_CORES);
	mDefaultRomsPath = read(ES_PATHS_DEFAULT_ROMS);
	readList(ES_PATHS_SYSTEM_CONFIG, mSystemConfigPaths);
	readList(ES_PATHS_SYSTEM_DATA, mSystemDataPaths);
	readList(ES_PATHS_ABSENT_FOLDERS, mAbsentFolders);

	mChosenRomsPath = read(ES_PATHS_CHOSEN_ROMS);
	mRootPath = read(ES_PATHS_ROOT);
	mSystemConfFilePath = read(ES_PATHS_SYSTEM_CONF_FILE);
	mLogPath = read(ES_PATHS_LOG);
	mScreenShotsPath = read(ES_PATHS_SCREENSHOTS);
	mSaveStatesPath = read(ES_PATHS_SAVES);
	mMusicPath = read(ES_PATHS_MUSIC);
	mUserMusicPath = read(ES_PATHS_USER_MUSIC);
	mThemesPath = read(ES_PATHS_THEMES);
	mUserThemesPath = read(ES_PATHS_USER_THEMES);
	mKeyboardMappingsPath = read(ES_PATHS_KEYBOARD_MAPPINGS);
	mUserKeyboardMappingsPath = read(ES_PATHS_USER_KEYBOARD_MAPPINGS);
	mDecorationsPath = read(ES_PATHS_DECORATIONS);
	mUserDecorationsPath = read(ES_PATHS_USER_DECORATIONS);
	mShadersPath = read(ES_PATHS_SHADERS);
	mUserShadersPath = read(ES_PATHS_USER_SHADERS);
	mVideoFiltersPath = read(ES_PATHS_VIDEO_FILTERS);
	mUserVideoFiltersPath = read(ES_PATHS_USER_VIDEO_FILTERS);
	mEmulationStationPath = read(ES_PATHS_EMULATIONSTATION);
	mTimeZonesPath = read(ES_PATHS_TIMEZONES);
	mBiosPath = read(ES_PATHS_BIOS);
	mRetroachivementSounds = read(ES_PATHS_RETROACHIEVEMENT_SOUNDS);
	mUserRetroachivementSounds = read(ES_PATHS_USER_RETROACHIEVEMENT_SOUNDS);
	mUserManualPath = read(ES_PATHS_USER_MANUAL);
	mVersionInfoPath = read(ES_PATHS_VERSION_INFO);
	mKodiPath = read(ES_PATHS_KODI);
}

Paths::Paths()
{
	es_paths_initialize(rustState(), rustHost());
	refreshMirrors();
}

std::string& Paths::getChosenRomsPath()
{
	return getInstance()->mChosenRomsPath;
}

std::vector<std::string>& Paths::getAbsentFolders()
{
	return getInstance()->mAbsentFolders;
}

std::string& Paths::getRootPath()
{
	return getInstance()->mRootPath;
}

std::string& Paths::getSystemConfFilePath()
{
	return getInstance()->mSystemConfFilePath;
}

std::string& Paths::getLogPath()
{
	return getInstance()->mLogPath;
}

std::string& Paths::getScreenShotPath()
{
	return getInstance()->mScreenShotsPath;
}

// The folders that the Windows portable layout separates from data (media, emulators, cores) and the
// usual folder of the games (library/roms instead of ~/ROMs); the other layouts keep them under data
// or the home directory (see PathsSystem::userFolders and the constructor in Rust).
const std::string& Paths::getMediaPath()
{
	return getInstance()->mMediaPath;
}

const std::string& Paths::getEmulatorsPath()
{
	return getInstance()->mEmulatorsPath;
}

const std::string& Paths::getCoresPath()
{
	return getInstance()->mCoresPath;
}

const std::string& Paths::getDefaultRomsPath()
{
	return getInstance()->mDefaultRomsPath;
}

// The games: ~/ROMs (library/roms on Windows portable), unless the player chose another folder
std::string Paths::getRomsPath()
{
	Paths* instance = getInstance();
	instance->syncState();

	std::string result;
	es_paths_field(rustState(), ES_PATHS_ROMS, &result, Utils::RustText::append);
	return result;
}

// Those of ChosenFolders.h that are absent: ES never creates them, their disk can be missing
bool Paths::isAbsent(const std::string& path)
{
	Paths* instance = getInstance();
	instance->syncState();
	return es_paths_is_absent(rustState(), view(path));
}

bool Paths::createUserDirectories()
{
	Paths* instance = getInstance();
	instance->syncState();
	return es_paths_create_user_directories(rustState(), rustHost());
}

// A new folder gets the ports and the shortcuts of the distribution
void Paths::installDefaultGames(const std::string& romsFolder)
{
	Paths* instance = getInstance();
	instance->syncState();
	es_paths_install_default_games(rustState(), rustHost(), view(romsFolder));
}

std::string& Paths::getHomePath()
{
	if (homePath.empty())
		es_paths_get_home(rustState(), rustHost(), &homePath, Utils::RustText::append);
	return homePath;
}

void Paths::setHomePath(const std::string& _path)
{
	homePath.clear();
	es_paths_set_home(rustState(), rustHost(), view(_path), &homePath, Utils::RustText::append);
}

std::string& Paths::getExePath()
{
	return exePath;
}

void Paths::setExePath(const std::string& _path)
{
	exePath.clear();
	es_paths_set_exe(rustState(), rustHost(), view(_path), &exePath, Utils::RustText::append);
}
