#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_SETTINGS_H
#define ES_APP_GUIS_GUI_ROMM_SETTINGS_H

#include "guis/GuiSettings.h"
#include "romm/RommConfig.h"

#include <functional>
#include <memory>

class TextComponent;

// RomM settings: server, pairing, library, media, collections and play time. Rust describes the rows
// (rust/es-utils/src/settings_page/romm.rs).
class GuiRommSettings : public GuiSettings
{
  public:
	explicit GuiRommSettings(Window* window);

  private:
	void openRow(EsRowAction action);
	std::shared_ptr<TextComponent> addState(const std::string& label, const std::string& state);
	void addAddress();
	void addAccount();
	void addLibraryState();
	void addSavesState();

	void reopen();
	void pairDevice();
	void enterPairingCode();
	void testConnection();
	void unpair();
	void editServerAddress(const std::string& title, const std::string& value, const std::function<void(std::string)>& save);
	void switchServer(const std::string& previousUrl);
	static void removeLibrary(Window* window, const std::string& previousUrl);

	void synchronize();
	void applyLibrary();
	void synchronizeSaves();

	void openMedia();
	void openSystems();
	void openCollections();
	void openBios();

	std::shared_ptr<TextComponent> mAccount;   // who is paired
};

#endif   // ES_APP_GUIS_GUI_ROMM_SETTINGS_H
