#pragma once

#include "GuiSettings.h"

class Window;

// Rust describes the rows: rust/es-utils/src/settings_page/accounts.rs
class GuiNetPlaySettings : public GuiSettings
{
public:
	GuiNetPlaySettings(Window* window, int selectItem = -1);

private:
	void loadCommunityRelayServers();
	void addRelayServerOptions(int selectItem);
};
