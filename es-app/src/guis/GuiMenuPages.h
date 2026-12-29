#pragma once
#ifndef ES_APP_GUIS_GUI_MENU_PAGES_H
#define ES_APP_GUIS_GUI_MENU_PAGES_H

#include "components/OptionListComponent.h"
#include "guis/GuiSettings.h"
#include <SystemData.h>
#include <ThemeData.h>
#include "utils/VectorEx.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Window;

struct DecorationSetInfo
{
	DecorationSetInfo() {}
	DecorationSetInfo(const std::string& _name, const std::string& _path, const std::string& _imageUrl)
	{
		name = _name;
		path = _path;
		imageUrl = _imageUrl;
	}

	std::string name;
	std::string path;
	std::string imageUrl;
};

// Settings pages of the main menu. GuiMenu owns the menu itself; this base class owns the rows
// of every page, grouped by settings area. The pages share the window pointer and the context
// structures below, which carry the handful of values (selected system, current emulator/core,
// theme view) that several rows need. Keeping them out of GuiMenu.h leaves the public header
// focused on the menu entry point and the pages other components open directly.
class GuiMenuPages
{
  public:
	explicit GuiMenuPages(Window* window)
	    : mWindow(window)
	{
	}

	// The settings pages close the menu with "delete this" through a GuiMenuPages pointer.
	// GuiMenuPages is not GuiMenu's first base, so the destructor must be virtual for that
	// delete to free the whole GuiMenu instead of an address inside it.
	virtual ~GuiMenuPages() = default;

	// State shared by the helpers of one settings page. Passing a single context keeps the
	// helper signatures short and makes the order in which rows are added explicit.
	struct ThemeConfigOption
	{
		std::string defaultSettingName;
		std::string subset;
		std::shared_ptr<OptionListComponent<std::string>> component;
	};

	struct ThemeConfigurationContext
	{
		Window* window = nullptr;
		GuiSettings* gui = nullptr;
		SystemData* system = nullptr;
		std::shared_ptr<ThemeData> theme;
		std::string systemTheme;
		std::string viewName;
		std::vector<Subset> themeSubSets;
		bool showGridFeatures = true;
		std::map<std::string, ThemeConfigOption> options;
		std::shared_ptr<OptionListComponent<std::string>> gamelistStyle;
		std::shared_ptr<OptionListComponent<std::string>> gridSize;
	};

	struct FeatureContext
	{
		Window* window = nullptr;
		GuiSettings* settings = nullptr;
		std::string configName;
		std::string system;
		std::string emulator;
		std::string core;
	};

	struct ConfigurationContext
	{
		Window* window = nullptr;
		GuiSettings* gui = nullptr;
		std::string title;
		std::string configName;
		SystemData* systemData = nullptr;
		FileData* fileData = nullptr;
		std::string currentEmulator;
		std::string currentCore;
		std::string launchedEmulator;
		CustomFeatures customFeatures;
		bool isRetroArch = false;
	};

	void openCollectionSystemSettings();
	void openConfigInput();
	void openScraperSettings();
	void openScreensaverOptions();
	void openSoundSettings();
	void openUISettings();
	void openUpdatesSettings();

	void openSystemSettings();
	void openGamesSettings();
	void openNetworkSettings(bool selectWifiEnable = false);
	void openWifiNetworks(int cursorIndex = 0);
	void openWifiNetwork(const std::string& slot, const std::function<void()>& onClose);
	void openSystemInformations();
	void openFolderSettings(const std::function<void()>& onClose = nullptr);
	void openDeveloperSettings();
	void openMissingBiosSettings();
	void exitKidMode();

	// windows
	void openEmulatorSettings();
	void openSystemEmulatorSettings(SystemData* system);

	// developer settings page
	void addDeveloperTools(GuiSettings* settings);

	// network settings page
	void addNetworkState(GuiSettings* settings);
	void addNetworkHostName(GuiSettings* settings);
	void addNetworkWifi(GuiSettings* settings, bool isChosen);
	void enableWifi(GuiSettings* settings, bool isEnabled);

	void addUpdateChannel(GuiSettings* settings);

	// system settings page
	void addSystemRow(GuiSettings* settings, EsRowAction action);
	void addSystemLanguageOptions(GuiSettings* settings);
	void addSystemKeyboardOptions(GuiSettings* settings);
	void addSystemTimezoneOptions(GuiSettings* settings);
	void addSystemPowerOptions(GuiSettings* settings);
	void addSystemUIModeOptions(GuiSettings* settings);
	void addSystemBrightnessOptions(GuiSettings* settings);
	void addSystemAudioOptions(GuiSettings* settings);

	// game settings page
	void addGameAchievementsEntry(GuiSettings* settings);
	void addGameBiosSettings(GuiSettings* settings);
	void addGameSavestateSettings(GuiSettings* settings);
	void addGameDefaultSettings(GuiSettings* settings);
	void addGameDefaultRow(GuiSettings* settings, EsRowAction action);
	void openTranslationSettings();
	void addGameSystemSettings(GuiSettings* settings);

	static void openWifiSettings(Window* win, const std::string& title, const std::string& data, const std::function<void(std::string)>& onsave);

	static std::shared_ptr<OptionListComponent<std::string>> createVideoResolutionModeOptionList(Window* window, const std::string& configname, const std::string& configoptname = "videomode", const std::string& output = "");
	static void popSpecificConfigurationGui(Window* mWindow, const std::string& title, const std::string& configName, SystemData* systemData, FileData* fileData);

	static void openLatencyReductionConfiguration(Window* mWindow, const std::string& configName);

	// The lists that the computer fills
	static void addVideoModeOption(Window* window, GuiSettings* page, const std::string& configName);
	static void addInstalledOption(Window* window, GuiSettings* page, const std::string& label, const std::string& key, const std::vector<std::string>& names);
	static void addShaderOption(Window* window, GuiSettings* page, const std::string& configName, const std::string& system = "", const std::string& emulator = "", const std::string& core = "");
	static void addVideoFilterOption(Window* window, GuiSettings* page, const std::string& configName, const std::string& system = "", const std::string& emulator = "", const std::string& core = "");

	static void addDecorationSetOptionListComponent(Window* window, GuiSettings* parentWindow, const std::vector<DecorationSetInfo>& sets, const std::string& configName = "global");
	static void createDecorationItemTemplate(Window* window, const std::vector<DecorationSetInfo>& sets, const std::string& data, ComponentListRow& row);

	static std::string getFeatureStorageName(const std::string& configName, const std::string& value);
	static std::string getInheritedFeatureValue(const std::string& storageName, const std::string& storedValue);
	static void addFeatureTextField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName);
	static void addFeatureSwitchField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue);
	static void addFeatureSliderField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue);
	static void addFeatureChoiceField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue, const std::string& inheritedValue);

	static void addFeatureItem(Window* window, GuiSettings* settings, const CustomFeature& feat, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core);
	static void addFeatures(const VectorEx<CustomFeature>& features, Window* window, GuiSettings* settings, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core, const std::string& defaultGroupName = "", bool addDefaultGroupOnlyIfNotFirst = false);

	// theme configuration page
	static void createThemeGamelistOptions(ThemeConfigurationContext& context);
	static void addThemeSubsetOptions(ThemeConfigurationContext& context);
	static void addThemeGamelistSystemOptions(ThemeConfigurationContext& context);
	static void applyThemeConfiguration(ThemeConfigurationContext& context);

	// per-system and per-game configuration page
	static void addConfigurationRow(const ConfigurationContext& context, EsRowAction action);
	static bool hasConfigurationNeed(const ConfigurationContext& context, const EsSettingsNeed& need);
	static void addConfigurationEmulatorChoice(const ConfigurationContext& context);
	static void addConfigurationDecorations(const ConfigurationContext& context);
	static void addConfigurationFeatures(const ConfigurationContext& context);
	static void addConfigurationPadToKeyboard(const ConfigurationContext& context);
	static void addConfigurationBootGame(const ConfigurationContext& context);

	bool checkNetwork();
	static void checkSelfUpdate(Window* window);
	static void installSelfUpdate(Window* window);

	static void saveSubsetSettings();
	static void loadSubsetSettings(const std::string& themeName);

  protected:
	Window* mWindow;
};

#endif   // ES_APP_GUIS_GUI_MENU_PAGES_H
