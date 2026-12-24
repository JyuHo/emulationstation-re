#pragma once
#ifndef ES_APP_GUIS_GUI_MENU_INTERNAL_H
#define ES_APP_GUIS_GUI_MENU_INTERNAL_H

// The main menu is split by settings area. The headers a page needs are gathered here so each
// translation unit starts with the same environment and stays focused on its own rows.
#include "guis/GuiMenu.h"

#include "system/SystemServices.h"

#include "components/BatteryIndicatorComponent.h"
#include "components/MultiLineMenuEntry.h"
#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiBezelInstaller.h"
#include "guis/GuiBios.h"
#include "guis/GuiBluetoothDevices.h"
#include "guis/GuiBluetoothPair.h"
#include "guis/GuiChallengesSettings.h"
#include "guis/GuiCollectionSystemsOptions.h"
#include "guis/GuiControllersSettings.h"
#include "guis/GuiDetectDevice.h"
#include "guis/GuiEmulatorCatalog.h"
#include "guis/GuiFavoriteMusicSelector.h"
#include "guis/GuiGamelistOptions.h"
#include "guis/GuiGeneralScreensaverOptions.h"
#include "guis/GuiHashStart.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiNetPlaySettings.h"
#include "guis/GuiOnline.h"
#include "guis/GuiRetroAchievements.h"
#include "guis/GuiRetroAchievementsSettings.h"
#include "guis/GuiRommSettings.h"
#include "guis/GuiScraperStart.h"
#include "guis/GuiSettings.h"
#include "guis/GuiSystemInformation.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiThemeInstaller.h"
#include "guis/GuiWifi.h"
#include "romm/RommConfig.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include "ApiSystem.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "EmulationStation.h"
#include "FavoriteMusicManager.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "GuiLoading.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "Paths.h"
#include "Scripting.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "TextToSpeech.h"
#include "ThreadedBluetooth.h"
#include "ThreadedHasher.h"
#include "VolumeControl.h"
#include "bezel/GameBezel.h"
#include "scrapers/ThreadedScraper.h"
#include "updates/SelfUpdater.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"

#include <LibretroRatio.h>
#include <SDL3/SDL_events.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// Strings that are translated even though they are only reached through a preset or a system
// command. Keeping them here leaves a single copy for every GuiMenu translation unit, so the
// extraction tools still see them exactly once.
#define fake_gettext_fade _("fade")
#define fake_gettext_fastfade _("fast fade")
#define fake_gettext_slide _("slide")
#define fake_gettext_fastslide _("fast slide")
#define fake_gettext_fadeslide _("fade & slide")
#define fake_gettext_instant _("instant")

#define fake_gettext_system _("System")
#define fake_gettext_architecture _("Architecture")
#define fake_gettext_diskformat _("Disk format")
#define fake_gettext_temperature _("Temperature")
#define fake_gettext_avail_memory _("Available memory")
#define fake_gettext_battery _("Battery")
#define fake_gettext_model _("Model")
#define fake_gettext_cpu_model _("Cpu model")
#define fake_gettext_cpu_number _("Cpu number")
#define fake_gettext_cpu_frequency _("Cpu max frequency")
#define fake_gettext_cpu_feature _("Cpu feature")

#define fake_gettext_available_memory _("Available Memory")
#define fake_gettext_display_resolution _("Display Resolution")
#define fake_gettext_display_refresh_rate _("Display Refresh Rate")
#define fake_gettext_opengl_driver_version _("OpenGL Driver Version")
#define fake_gettext_vulkan_driver_name _("Vulkan Driver Name")
#define fake_gettext_vulkan_driver_version _("Vulkan Driver Version")
#define fake_gettext_data_partition_format _("Data Partition Format")
#define fake_gettext_data_partition_available_space _("Data Partition Available Space")
#define fake_gettext_network_ip_address _("Network IP Address")
#define fake_gettext_uefi_boot _("UEFI Boot")
#define fake_gettext_secure_boot _("Secure Boot")

#define fake_gettext_simple_bilinear_simple pgettext("game_options", "SHARP-BILINEAR-SIMPLE")
#define fake_gettext_scanlines pgettext("game_options", "SCANLINES")
#define fake_gettext_retro pgettext("game_options", "RETRO")
#define fake_gettext_enhanced pgettext("game_options", "ENHANCED")
#define fake_gettext_curvature pgettext("game_options", "CURVATURE")
#define fake_gettext_zfast pgettext("game_options", "ZFAST")
#define fake_gettext_flatten_glow pgettext("game_options", "FLATTEN-GLOW")
#define fake_gettext_rgascaling pgettext("game_options", "RGA SCALING")

#define fake_gettext_glvendor _("VENDOR")
#define fake_gettext_glvrenderer _("RENDERER")
#define fake_gettext_glversion _("VERSION")
#define fake_gettext_glslversion _("SHADERS")

#define fake_gettext_disk_internal _("INTERNAL")
#define fake_gettext_disk_external _("ANY EXTERNAL")

#define fake_gettext_resolution_max_1K _("maximum 1920x1080")
#define fake_gettext_resolution_max_640 _("maximum 640x480")

// Helpers shared by several menu sections. They are defined once in GuiMenuInternal.cpp; the
// declarations live here so the menu pages can stay in separate files.
namespace GuiMenuInternal
{
	bool isRetroArchEmulator(const std::string& emulator);
	bool isStandaloneBezelEmulator(const std::string& emulator);

	// wifi.ssid is the first network, wifiN.ssid the following ones.
	std::vector<std::string> getOtherWifiSlots();
	std::string getOtherWifiNetworksState();
	std::vector<std::string> getWifiSlots();
	std::string getFreeWifiSlot();
	void compactWifiSlots();
	void useWifiNetwork(Window* window, const std::string& ssid, const std::function<void()>& onComplete = {});
}   // namespace GuiMenuInternal

#endif   // ES_APP_GUIS_GUI_MENU_INTERNAL_H
