#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_SETTINGS_H
#define ES_APP_GUIS_GUI_ROMM_SETTINGS_H

#include "guis/GuiSettings.h"
#include "romm/RommConfig.h"

#include <memory>

class SwitchComponent;
class TextComponent;

// RomM connection settings: server address, pairing and credentials.
// Library, downloads and media settings are added in the next phases.
class GuiRommSettings : public GuiSettings
{
public:
	explicit GuiRommSettings(Window* window);

	static void open(Window* window);

private:
	Romm::RommConfig currentConfig();

	void reopen();
	void pairDevice();
	void enterPairingCode();
	void testConnection();
	void unpair();

	std::shared_ptr<SwitchComponent> mEnabled;
	std::shared_ptr<SwitchComponent> mInsecure;
	std::shared_ptr<TextComponent> mStatus;

	bool mWasEnabled;
	bool mNeedsMenuReload;
};

#endif // ES_APP_GUIS_GUI_ROMM_SETTINGS_H
