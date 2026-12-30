#pragma once
#ifndef ES_APP_VIEWS_UI_MODE_CONTROLLER_H
#define ES_APP_VIEWS_UI_MODE_CONTROLLER_H

#include <string>
#include <vector>

#include "Settings.h"

class FileData;
class InputConfig;
class ViewController;

struct Input;
struct EsUIModeController;

class UIModeController : public ISettingsChangedEvent
{
public:
	static UIModeController* getInstance();
	~UIModeController();

	static bool LoadEmptySystems();

	// Monitor input for UI mode change, returns true (consumes input) when UI mode change is triggered.
	bool listen(InputConfig* config, Input input);

	// Get the current Passphrase as a (unicode) formatted, comma-separated, string.
	std::string getFormattedPassKeyStr();

	// Check for change in UI mode.
	void monitorUIMode();

	bool isUIModeFull();
	bool isUIModeKid();
	bool isUIModeKiosk();

	std::vector<std::string> getUIModes();

	void onSettingChanged(const std::string& name) override;

private:
	UIModeController();

	static UIModeController* sInstance;
	// The passkey sequence and the UI mode are kept in Rust (es-utils/src/ui_mode.rs).
	EsUIModeController* mState;
};

#endif   // ES_APP_VIEWS_UI_MODE_CONTROLLER_H
