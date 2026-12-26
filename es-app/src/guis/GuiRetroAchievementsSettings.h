#pragma once

#include "GuiSettings.h"

class Window;

// Rust describes the rows: rust/es-utils/src/settings_page/accounts.rs
class GuiRetroAchievementsSettings : public GuiSettings
{
public:
	GuiRetroAchievementsSettings(Window* window);
};
