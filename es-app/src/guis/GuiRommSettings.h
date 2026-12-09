#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_SETTINGS_H
#define ES_APP_GUIS_GUI_ROMM_SETTINGS_H

#include "guis/GuiSettings.h"
#include "romm/RommConfig.h"

#include <functional>
#include <memory>

class SwitchComponent;
class TextComponent;

// RomM settings: server, pairing, library, media, collections and play time.
class GuiRommSettings : public GuiSettings
{
  public:
	explicit GuiRommSettings(Window* window);

	static void open(Window* window);

  private:
	void setupIntegration();
	void setupServer();
	void setupAccount();
	void setupLibrary();
	void setupSettings();
	void setupFinalize();

	Romm::RommConfig currentConfig();

	void reopen();
	void pairDevice();
	void enterPairingCode();
	void testConnection();
	void unpair();
	void editServerAddress(const std::string& title, const std::string& value, const std::function<void(std::string)>& save);
	void switchServer(const std::string& previousUrl);

	void openMedia();
	void openMediaSelection(bool fromLibrary);
	void openSystems();
	void openCollections();
	void openBios();

	std::shared_ptr<SwitchComponent> mEnabled;
	std::shared_ptr<SwitchComponent> mInsecure;
	std::shared_ptr<TextComponent> mStatus;

	bool mWasEnabled;
	bool mNeedsMenuReload;
};

#endif   // ES_APP_GUIS_GUI_ROMM_SETTINGS_H
