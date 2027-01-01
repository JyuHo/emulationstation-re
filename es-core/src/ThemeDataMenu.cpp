// Menu theme helper.
//
// Builds the ThemeMenu object used by the main menu from a theme file. The
// helper validates menu-specific elements and keeps the menu independent from
// the game-list views.
#include "ThemeData.h"

#include "resources/Font.h"

#include <map>
#include <string>

// Menu entries are optional: a theme can override only the menu background,
// icons or button art and keep the defaults for everything else. The
// constructor copies the defaults before applying the theme values.
//
// ThemeMenu also owns the parsed icon and button paths, so the menu does not
// have to re-read the theme when it is rebuilt. Missing files fall back to the
// bundled resources.
void loadMenuTheme(ThemeData::ThemeMenu& menu, ThemeData* theme, std::map<std::string, std::string>& menuIcons);

ThemeData::ThemeMenu::ThemeMenu(ThemeData* theme)
{
	Title.font = Font::get(FONT_SIZE_LARGE, Font::getDefaultPath(), true);
	Footer.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Text.font = Font::get(FONT_SIZE_MEDIUM, Font::getDefaultPath(), true);
	TextSmall.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Group.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);

	loadMenuTheme(*this, theme, mMenuIcons);
}
