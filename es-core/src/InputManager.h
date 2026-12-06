#pragma once
#ifndef ES_CORE_INPUT_MANAGER_H
#define ES_CORE_INPUT_MANAGER_H

#include <SDL3/SDL_joystick.h>
#include <map>
#include <pugixml/src/pugixml.hpp>
#include <utils/Delegate.h>

#include "GunManager.h"

class InputConfig;
class Window;
class GunManager;

union SDL_Event;

struct PlayerDeviceInfo
{
	int index;
	int batteryLevel;
	bool isWheel;
};

class IJoystickChangedEvent
{
  public:
	virtual void onJoystickChanged() = 0;
};

// you should only ever instantiate one of these, by the way
// Global input manager.
//
// Owns the SDL joystick handles, the input configuration per device and the
// player-to-device mapping. It translates SDL events into the Input objects
// consumed by the GUI, reloads configurations when controllers are plugged or
// removed, and exposes the last-known player indexes to the rest of the
// frontend. Implementation files are split by responsibility (events,
// configuration parsing, device rebuilds and player mapping).
class InputManager
{
  public:
	static InputManager* getInstance();

	virtual ~InputManager();

	void writeDeviceConfig(InputConfig* config);
	void doOnFinish();
	static std::string getConfigPath();

	void init();
	void deinit();

	int getNumJoysticks();
	int getNumConfiguredDevices();

	std::vector<InputConfig*> getInputConfigs();

	// Configured controllers by player (0-based), as they will be handed to the emulator
	std::map<int, InputConfig*> getPlayersConfigs()
	{
		return computePlayersConfigs();
	}

	bool parseEvent(const SDL_Event& ev, Window* window);

	void updateGuns(Window* window);
	std::vector<Gun*>& getGuns()
	{
		return mGunManager->getGuns();
	}

	// this list helps to convert mice to guns
	std::vector<std::string> getMice();

	std::string configureEmulators();

	// information about last association players/pads
	std::map<int, PlayerDeviceInfo>& lastKnownPlayersDeviceIndexes()
	{
		return m_lastKnownPlayersDeviceIndexes;
	}
	void computeLastKnownPlayersDeviceIndexes();

	void updateBatteryLevel(int id, const std::string& device, const std::string& devicePath, int level);

	static Delegate<IJoystickChangedEvent> joystickChanged;

	GunManager* getGunManager()
	{
		return mGunManager;
	}

	void sendMouseClick(Window* window, int button);
	InputConfig* getInputConfigByDevice(int deviceId);

  private:
	InputManager();

	GunManager* mGunManager;

	static InputManager* mInstance;
	static const int DEADZONE = 23000;
	static std::string getTemporaryConfigPath();

	void loadDefaultKBConfig();
	void loadDefaultGunConfig();

	std::map<std::string, int> mJoysticksInitialValues;
	std::map<SDL_JoystickID, SDL_Joystick*> mJoysticks;
	std::map<SDL_JoystickID, InputConfig*> mInputConfigs;

	InputConfig* mMouseButtonsInputConfig;
	InputConfig* mKeyboardInputConfig;
	InputConfig* mGunInputConfig;
	InputConfig* mCECInputConfig;

	std::map<SDL_JoystickID, std::vector<int>> mPrevAxisValues;
	std::map<int, PlayerDeviceInfo> m_lastKnownPlayersDeviceIndexes;
	std::map<int, InputConfig*> computePlayersConfigs();

	bool initialized() const;
	bool loadInputConfig(InputConfig* config);   // returns true if successfully loaded, false if not (or didn't exist)
	bool loadFromSdlMapping(InputConfig* config, const std::string& mapping);

	bool tryLoadInputConfig(const std::string& path, InputConfig* config, bool allowApproximate = true);
	// Batocera's mappings (es_input_batocera.cfg): their GUIDs have no name CRC, their names are
	// the evdev names and they number the controls as RetroArch's udev driver (EvdevLayout)
	bool tryLoadBatoceraInputConfig(const std::string& path, InputConfig* config);

	void clearJoysticks();
	void rebuildAllJoysticks(bool deinit = true);
};

#endif   // ES_CORE_INPUT_MANAGER_H
