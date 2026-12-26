#include "Settings.h"

#include "utils/Platform.h"

#include <algorithm>

// Populates every setting with its build-time default. The maps are cleared
// first so a reload starts from a known state; command-line overrides are
// applied by init() after this call.
void Settings::setDefaults()
{
	mWasChanged = false;
	mBoolMap.clear();
	mIntMap.clear();

	mBoolMap["BackgroundJoystickInput"] = false;
	mBoolMap["CheckUpdatesAtStartup"] = true;
	mBoolMap["ParseGamelistOnly"] = false;
	mBoolMap["ShowHiddenFiles"] = false;
	mBoolMap["ShowParentFolder"] = true;
	mBoolMap["GroupCloneGames"] = false;
	mBoolMap["ShowVersionSelectorOnLaunch"] = false;
	mBoolMap["ShowVersionsIcon"] = true;
	mBoolMap["IgnoreLeadingArticles"] = Settings::_IgnoreLeadingArticles;
	mBoolMap["ShowFoldersFirst"] = Settings::_ShowFoldersFirst;
	mBoolMap["DrawFramerate"] = false;
	mBoolMap["RenderOnDemand"] = true;     // skip frames identical to the one on screen
	mBoolMap["MenuBackdropBlur"] = true;   // frosted-glass background behind modal dialogs
	mBoolMap["VideoPreviews"] = true;
	mBoolMap["EcoMode"] = false;
	mBoolMap["TextSubpixel"] = false;
	mBoolMap["ScrollLoadMedias"] = false;
	mBoolMap["ShowExit"] = true;
	mBoolMap["ExitOnRebootRequired"] = false;
	mBoolMap["Windowed"] = false;
	mBoolMap["SplashScreen"] = true;
	mStringMap["AlternateSplashScreen"] = "";
	mBoolMap["SplashScreenProgress"] = true;
	mBoolMap["StartupOnGameList"] = false;
	mStringMap["StartupSystem"] = "lastsystem";
	mStringMap["ShowTags"] = "";
	mBoolMap["UseFileCache"] = true;

	mBoolMap["ShowOnlyExit"] = false;
	mBoolMap["FullscreenBorderless"] = false;
	mBoolMap["TTS"] = false;

	mIntMap["MonitorID"] = -1;

	mBoolMap["UseOSK"] = true;   // on screen keyboard
	mBoolMap["DrawClock"] = Settings::_DrawClock;
	mBoolMap["ClockMode12"] = Settings::_ClockMode12;
	mBoolMap["ShowControllerNotifications"] = true;
	mBoolMap["ShowGunsNotifications"] = true;
	mBoolMap["ShowControllerActivity"] = Settings::_ShowControllerActivity;
	mBoolMap["ShowControllerBattery"] = Settings::_ShowControllerBattery;
	mIntMap["SystemVolume"] = 95;
	mBoolMap["Overscan"] = false;
	mStringMap["Language"] = "";   // the one of the system
	mStringMap["INPUT P1"] = "DEFAULT";
	mStringMap["INPUT P2"] = "DEFAULT";
	mStringMap["INPUT P3"] = "DEFAULT";
	mStringMap["INPUT P4"] = "DEFAULT";
	mStringMap["INPUT P5"] = "DEFAULT";
	mStringMap["Overclock"] = "none";

	mBoolMap["VSync"] = Settings::_VSync;
	mStringMap["FolderViewMode"] = "never";
	mStringMap["HiddenSystems"] = "";

	mBoolMap["PublicWebAccess"] = false;
	mStringMap["WebAccessPassword"] = "";   // needed to manage files from the network
	mBoolMap["FirstJoystickOnly"] = false;
	mBoolMap["EnableSounds"] = false;
	mBoolMap["ShowHelpPrompts"] = true;
	mBoolMap["ScrapeRatings"] = true;
	mBoolMap["ScrapeNames"] = true;
	mBoolMap["ScrapeDescription"] = true;
	mBoolMap["ScrapePadToKey"] = true;
	mBoolMap["ScrapeOverWrite"] = true;
	mBoolMap["IgnoreGamelist"] = false;
	mBoolMap["HideConsole"] = true;
	mBoolMap["QuickSystemSelect"] = true;
	mBoolMap["MoveCarousel"] = true;
	mBoolMap["SaveGamelistsOnExit"] = true;
	mStringMap["ShowBattery"] = "text";
	mBoolMap["CheckBiosesAtLaunch"] = true;
	mBoolMap["RemoveMultiDiskContent"] = true;
	mBoolMap["PackGamelists"] = false;
	mBoolMap["BuildMultiDiskContentCache"] = false;

	mBoolMap["ShowNetworkIndicator"] = Settings::_ShowNetworkIndicator;

	mBoolMap["Debug"] = false;

	mBoolMap["InvertButtons"] = false;

	mBoolMap["GameOptionsAtNorth"] = false;
	mBoolMap["LoadEmptySystems"] = false;
	mBoolMap["HideUniqueGroups"] = true;
	mBoolMap["DrawGunCrosshair"] = true;

	mIntMap["RecentlyScrappedFilter"] = 3;
	mIntMap["ScraperMediaFilter"] = 1;
	mIntMap["IndexDirectoryDepth"] = 0;   // 0 = unlimited

	mIntMap["ScreenSaverTime"] = Settings::_ScreenSaverTime;
	mIntMap["FpsLimit"] = 0;
	mIntMap["AntiAliasing"] = 0;
	mIntMap["ScraperResizeWidth"] = 640;
	mIntMap["ScraperResizeHeight"] = 0;

	// Dynamically scale MaxVRAM based on total system RAM
	// getTotalSystemMemory returns bytes, divide by 1024^2 for MB
	unsigned long long totalRamBytes = Utils::Platform::getTotalSystemMemory();
	int totalRamMB = static_cast<int>(totalRamBytes / (1024ULL * 1024ULL));

	// Fallback to 128MB VRAM if RAM detection fails (returns 0)
	if (totalRamMB == 0 || totalRamMB <= 1024)   // NOLINT
	{
		mIntMap["MaxVRAM"] = 128;
	}
	else if (totalRamMB <= 2048)
	{
		mIntMap["MaxVRAM"] = 256;
	}
	else if (totalRamMB <= 4096)
	{
		mIntMap["MaxVRAM"] = 384;
	}
	else
	{
		mIntMap["MaxVRAM"] = 512;
	}

	mStringMap["TransitionStyle"] = "auto";
	mStringMap["GameTransitionStyle"] = "auto";
	mStringMap["UpdateChannel"] = "stable";

	mStringMap["ThemeSet"] = "";
	mStringMap["ScreenSaverBehavior"] = "dim";
	mStringMap["GamelistViewStyle"] = "automatic";

	mStringMap["Scraper"] = "ScreenScraper";
	mStringMap["ScreenScraperUser"] = "";
	mStringMap["ScreenScraperPass"] = "";
	mStringMap["ScreenScraperDevID"] = "";
	mStringMap["ScreenScraperDevPassword"] = "";
	mStringMap["HfsDBUser"] = "";
	mStringMap["HfsDBPassword"] = "";
	mStringMap["GamesDBAPIKey"] = "";
	mStringMap["CheevosWebAPIKey"] = "";
	mStringMap["IGDBClientID"] = "";
	mStringMap["IGDBSecret"] = "";
	mStringMap["SteamGridDBAPIKey"] = "";
	mBoolMap["SteamGridDBPreferred"] = false;
	mStringMap["ScrapperImageSrc"] = "ss";
	mStringMap["ScrapperThumbSrc"] = "box-2D";
	mStringMap["ScrapperLogoSrc"] = "wheel";
	mBoolMap["ScrapeVideos"] = false;
	mBoolMap["ScrapeShortTitle"] = false;

	mBoolMap["ScreenSaverDateTime"] = false;
	mStringMap["ScreenSaverDateFormat"] = "%Y-%m-%d";
	mStringMap["ScreenSaverTimeFormat"] = "%H:%M:%S";
	mBoolMap["ScreenSaverMarquee"] = true;
	mBoolMap["ScreenSaverControls"] = true;
	mStringMap["ScreenSaverGameInfo"] = "never";
	mBoolMap["StretchVideoOnScreenSaver"] = false;
	mStringMap["PowerSaverMode"] = "default";

	mBoolMap["StopMusicOnScreenSaver"] = true;

	mBoolMap["RetroachievementsMenuitem"] = true;
	mBoolMap["OnlineMenuitem"] = true;
	mIntMap["ScreenSaverSwapImageTimeout"] = 10000;
	mBoolMap["SlideshowScreenSaverStretch"] = false;
	mBoolMap["SlideshowScreenSaverCustomImageSource"] = false;
	mStringMap["SlideshowScreenSaverImageFilter"] = ".png,.jpg";
	mBoolMap["SlideshowScreenSaverRecurse"] = false;
	mBoolMap["SlideshowScreenSaverGameName"] = true;
	mStringMap["ScreenSaverDecorations"] = "systems";

	mBoolMap["ShowCheevosIcon"] = true;

	mBoolMap["ShowWheelIconOnGames"] = true;
	mBoolMap["ShowGunIconOnGames"] = true;
	mBoolMap["ShowTrackballIconOnGames"] = true;
	mBoolMap["ShowSpinnerIconOnGames"] = true;

	mBoolMap["SlideshowScreenSaverCustomVideoSource"] = false;
	mStringMap["SlideshowScreenSaverVideoFilter"] = ".mp4,.avi";
	mBoolMap["SlideshowScreenSaverVideoRecurse"] = false;

	// This setting only applies to raspberry pi but set it for all platforms so
	// we don't get a warning if we encounter it on a different platform
	mBoolMap["VideoOmxPlayer"] = false;

	mBoolMap["ScreenSaverOmxPlayer"] = false;

	mIntMap["ScreenSaverSwapVideoTimeout"] = 30000;

	mBoolMap["VideoAudio"] = true;
	mBoolMap["ScreenSaverVideoMute"] = false;
	mBoolMap["VideoLowersMusic"] = true;
	mBoolMap["VolumePopup"] = Settings::_VolumePopup;
	mBoolMap["RightStickVolume"] = true;

	mIntMap["MusicVolume"] = 128;

	// Audio out device for Video playback using OMX player.
	mStringMap["OMXAudioDev"] = "both";
	mStringMap["CollectionSystemsAuto"] = "all,favorites";   // 2players,4players,favorites,recent
	mStringMap["CollectionSystemsCustom"] = "";
	mBoolMap["SortAllSystems"] = true;
	mStringMap["SortSystems"] = "manufacturer";

	mStringMap["UseCustomCollectionsSystemEx"] = "";

	mBoolMap["HiddenSystemsShowGames"] = true;
	mBoolMap["CollectionShowSystemInfo"] = true;
	mBoolMap["FavoritesFirst"] = false;

	mBoolMap["LocalArt"] = false;
	mBoolMap["WebServices"] = false;

	// Audio out device for volume control
	mStringMap["AudioDevice"] = "Master";

	mStringMap["AudioCard"] = "default";
	mStringMap["UIMode"] = "Full";
	mStringMap["UIMode_passkey"] = "aaaba";
	mBoolMap["ForceKiosk"] = false;
	mBoolMap["ForceKid"] = false;
	mBoolMap["ForceDisableFilters"] = false;

	mStringMap["ThemeColorSet"] = "";
	mStringMap["ThemeIconSet"] = "";
	mStringMap["ThemeMenu"] = "";
	mStringMap["ThemeSystemView"] = "";
	mStringMap["ThemeGamelistView"] = "";
	mStringMap["ThemeRegionName"] = "";
	mStringMap["DefaultGridSize"] = "";

	mBoolMap["ThreadedLoading"] = true;
	mBoolMap["AsyncImages"] = true;
	mBoolMap["PreloadUI"] = false;
	mBoolMap["PreloadMedias"] = Settings::_PreloadMedias;
	mBoolMap["OptimizeVRAM"] = true;
	mBoolMap["OptimizeVideo"] = true;

	mBoolMap["ShowFilenames"] = false;

	mBoolMap["HideWindow"] = false;

	mBoolMap["HideWindowFullReinit"] = false;

	// the in-game quick settings card; ControlCenterHotkey is the button held with Hotkey
	mBoolMap["ControlCenter"] = true;
	mStringMap["ControlCenterHotkey"] = "select";

	mIntMap["WindowWidth"] = 0;
	mIntMap["WindowHeight"] = 0;
	mIntMap["ScreenWidth"] = 0;
	mIntMap["ScreenHeight"] = 0;
	mIntMap["ScreenOffsetX"] = 0;
	mIntMap["ScreenOffsetY"] = 0;
	mIntMap["ScreenRotate"] = 0;

	mStringMap["INPUT P1NAME"] = "DEFAULT";
	mStringMap["INPUT P2NAME"] = "DEFAULT";
	mStringMap["INPUT P3NAME"] = "DEFAULT";
	mStringMap["INPUT P4NAME"] = "DEFAULT";
	mStringMap["INPUT P5NAME"] = "DEFAULT";
	mStringMap["INPUT P6NAME"] = "DEFAULT";
	mStringMap["INPUT P7NAME"] = "DEFAULT";
	mStringMap["INPUT P8NAME"] = "DEFAULT";

	// Audio settings
	mBoolMap["audio.bgmusic"] = Settings::_BackgroundMusic;
	mBoolMap["audio.persystem"] = false;
	mBoolMap["audio.display_titles"] = true;
	mBoolMap["audio.thememusics"] = true;
	mIntMap["audio.display_titles_time"] = 10;

	mBoolMap["NetPlayCheckIndexesAtStart"] = false;
	mBoolMap["NetPlayAutomaticallyCreateLobby"] = false;
	mBoolMap["NetPlayShowOnlyRelayServerGames"] = false;
	mBoolMap["NetPlayShowMissingGames"] = false;

	mBoolMap["CheevosCheckIndexesAtStart"] = false;

	mBoolMap["AllImagesAsync"] = true;

	mFloatMap["GunMoveTolerence"] = 2.5;

	mDefaultBoolMap = mBoolMap;
	mDefaultIntMap = mIntMap;
	mDefaultFloatMap = mFloatMap;
	mDefaultStringMap = mStringMap;
}
