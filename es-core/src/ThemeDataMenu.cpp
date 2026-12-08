// Menu theme helper.
//
// Builds the ThemeMenu object used by the main menu from a theme file. The
// helper validates menu-specific elements and keeps the menu independent from
// the game-list views.
#include "ThemeData.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/NinePatchComponent.h"
#include "components/VideoVlcComponent.h"
#include "components/PostProcessShaderComponent.h"
#include "components/StackPanelComponent.h"
#include "components/ClockComponent.h"
#include "components/NetworkIconComponent.h"
#include "components/BatteryIconComponent.h"
#include "components/BatteryTextComponent.h"
#include "components/WebImageComponent.h"
#include "components/RatingComponent.h"
#include "components/RectangleComponent.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Platform.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include <algorithm>
#include "LocaleES.h"
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

// Menu entries are optional: a theme can override only the menu background,
// icons or button art and keep the defaults for everything else. The
// constructor copies the defaults before applying the theme values.
//
// ThemeMenu also owns the parsed icon and button paths, so the menu does not
// have to re-read the theme when it is rebuilt. Missing files fall back to the
// bundled resources.
void loadMenuTheme(ThemeData::ThemeMenu& menu, ThemeData* theme);

ThemeData::ThemeMenu::ThemeMenu(ThemeData* theme)
{
	Title.font = Font::get(FONT_SIZE_LARGE, Font::getDefaultPath(), true);
	Footer.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Text.font = Font::get(FONT_SIZE_MEDIUM, Font::getDefaultPath(), true);
	TextSmall.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Group.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);

	loadMenuTheme(*this, theme);
	const ThemeData::ThemeElement* elem = theme->getElement("menu", "menuicons", "menuIcons");
	if (elem)
	{
		for (const auto& prop : elem->properties)
		{
			std::string path = prop.second.s;
			if (!path.empty() && ResourceManager::getInstance()->fileExists(path))
				mMenuIcons[prop.first] = path;
		}
	}

	// switch auto
	std::string language = SystemConf::getInstance()->get("system.language");
	std::string auto_lang = ":/auto_" + language + ".svg";
	if (ResourceManager::getInstance()->fileExists(auto_lang))
		Icons.onoffauto = auto_lang;
}
