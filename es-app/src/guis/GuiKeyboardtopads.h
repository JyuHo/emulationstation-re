#pragma once
#ifndef ES_APP_GUIS_GUI_KEYBOARDTOPADS_H
#define ES_APP_GUIS_GUI_KEYBOARDTOPADS_H

#include "GuiSettings.h"

#include <memory>

struct EsPads;
struct EsPadsButton;
struct Keyboardtopad;

// A keyboard that is seen as pads: which key is which button of which player, a tab for each player and one for the
// hotkeys. The rules are in Rust: rust/es-utils/src/keyboard_pads.rs
class GuiKeyboardtopads : public GuiSettings
{
  public:
	GuiKeyboardtopads(Window* window, const Keyboardtopad& ktp);
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	void loadActivePage();
	void loadPlayerPage();
	void loadHotkeysPage();
	void addButton(const EsPadsButton& button);

	std::string keyOf(const std::string& value);
	void askKey(const std::string& value, const std::shared_ptr<TextComponent>& shown);
	void save();

	std::string mConfig;
	std::string mDevicePath;
	std::unique_ptr<EsPads, void (*)(EsPads*)> mPads;
	bool mNeedsSave;
};

#endif   // ES_APP_GUIS_GUI_KEYBOARDTOPADS_H
