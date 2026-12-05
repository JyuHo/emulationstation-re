#pragma once

#include "GuiSettings.h"

#include <memory>
#include <vector>

class Window;
template <typename T>
class OptionListComponent;

// A detected controller. The option lists keep stable pointers to these
// copies instead of pointers into the live InputManager configuration.
class InputConfigInfo
{
  public:
	InputConfigInfo(const std::string& ideviceName, const std::string& ideviceGUIDString, const std::string& idevicePath)
	{
		name = ideviceName;
		guid = ideviceGUIDString;
		path = idevicePath;
	}

	std::string name;
	std::string guid;
	std::string path;
};

// Controller settings page: mapping, bluetooth, display options, player
// assignment and the links to the gun and hotkey sub-pages.
class GuiControllersSettings : public GuiSettings
{
  public:
	static std::string getControllersSettingsLabel();
	static void openControllersSettings(Window* wnd, int autoSel = 0);

	GuiControllersSettings(Window* wnd, int autosel = 0);
	~GuiControllersSettings() override;

  private:
	// Handle shared by the player rows and their save callback.
	using PlayerOption = std::shared_ptr<OptionListComponent<InputConfigInfo*>>;

	void setupMenuEntries();
	void setupDisplayOptions(int autoSel);
	std::vector<PlayerOption> setupPlayerAssignments();
	void setupPlayerSave(const std::vector<PlayerOption>& options);

	// Sub-pages opened from the menu entries above.
	void openControllersSpecificSettings_sindengun();
	void openControllersSpecificSettings_wiigun();
	void openControllersSpecificSettings_steamdeckgun();
	void openControllersHotkeys();
	void openGlobalHotkeys();
	void openKeyboardtopads();
	void initializeGlobalHotkeys(Window* window, GuiSettings* s);
	void declareGlobalHotkey(Window* window, GuiSettings* s);

	// Owned controller copies referenced by the option lists.
	std::vector<InputConfigInfo*> mLoadedInput;
	void clearLoadedInput();
};
