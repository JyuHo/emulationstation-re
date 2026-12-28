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
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include "resources/ResourceManager.h"
#include <unordered_set>

// Applies the menu background, text, grid, switch, slider and button
// elements to an existing ThemeMenu. Every attribute is optional: when the
// theme omits it, the default from the ThemeMenu constructor is kept.
//
// Paths are validated against the resource manager before being stored, so a
// missing image falls back to the bundled resource instead of failing at
// render time. Custom shaders are parsed with the same helper as the rest of
// the theme. Menu entries that are absent keep their default colors and fonts.
void loadMenuTheme(ThemeData::ThemeMenu& menu, ThemeData* theme)
{
	auto elem = theme->getElement("menu", "menubg", "menuBackground");
	if (elem)
	{
		if (elem->has("path") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("path")))
			menu.Background.path = elem->get<std::string>("path");

		if (elem->has("fadePath") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("fadePath")))
			menu.Background.fadePath = elem->get<std::string>("fadePath");

		if (elem->has("color"))
		{
			menu.Background.color = elem->get<unsigned int>("color");
			menu.Background.centerColor = menu.Background.color;
		}

		if (elem->has("centerColor"))
		{
			menu.Background.centerColor = elem->get<unsigned int>("centerColor");
			if (!elem->has("color"))
				menu.Background.color = menu.Background.centerColor;
		}

		if (elem->has("cornerSize"))
			menu.Background.cornerSize = elem->get<Vector2f>("cornerSize");

		if (elem->has("scrollbarColor"))
			menu.Background.scrollbarColor = elem->get<unsigned int>("scrollbarColor");

		if (elem->has("scrollbarSize"))
			menu.Background.scrollbarSize = elem->get<float>("scrollbarSize");

		if (elem->has("scrollbarCorner"))
			menu.Background.scrollbarCorner = elem->get<float>("scrollbarCorner");

		if (elem->has("scrollbarAlignment"))
			menu.Background.scrollbarAlignment = elem->get<std::string>("scrollbarAlignment");

		ThemeData::parseCustomShader(elem, &menu.Background.shader, "fadeShader");
		ThemeData::parseCustomShader(elem, &menu.Background.menuShader, "menuShader");
	}

	elem = theme->getElement("menu", "menutitle", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			menu.Title.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_LARGE), true);
		if (elem->has("color"))
			menu.Title.color = elem->get<unsigned int>("color");
		if (elem->has("selectorColor"))
			menu.Title.selectorColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menufooter", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			menu.Footer.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), true);
		if (elem->has("color"))
			menu.Footer.color = elem->get<unsigned int>("color");
		if (elem->has("selectorColor"))
			menu.Footer.selectorColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menugrid", "menuGrid");
	if (elem)
	{
		if (elem->has("separatorColor"))
		{
			menu.Grid.hasSeparatorColor = true;
			menu.Grid.separatorColor = elem->get<unsigned int>("separatorColor");
		}
	}

	elem = theme->getElement("menu", "menutextsmall", "menuTextSmall");
	if (elem)
	{
		menu.Group.visible = true;

		if (elem->has("fontPath") || elem->has("fontSize"))
		{
			menu.TextSmall.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), true);
			menu.Group.font = menu.TextSmall.font;
		}

		if (elem->has("color"))
		{
			menu.TextSmall.color = elem->get<unsigned int>("color");
			menu.Group.color = menu.TextSmall.color;
		}

		if (elem->has("selectedColor"))
			menu.Text.selectedColor = elem->get<unsigned int>("selectedColor");
		if (elem->has("selectorColor"))
			menu.Text.selectedColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menutext", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			menu.Text.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_MEDIUM), true);

		if (elem->has("color"))
			menu.Text.color = elem->get<unsigned int>("color");
		if (elem->has("separatorColor"))
		{
			menu.Text.separatorColor = elem->get<unsigned int>("separatorColor");
			menu.Group.separatorColor = menu.Text.separatorColor;
		}
		if (elem->has("selectedColor"))
			menu.Text.selectedColor = elem->get<unsigned int>("selectedColor");
		if (elem->has("selectorColor"))
		{
			menu.Text.selectorColor = elem->get<unsigned int>("selectorColor");
			menu.Text.selectorGradientColor = menu.Text.selectorColor;
		}
		if (elem->has("selectorColorEnd"))
			menu.Text.selectorGradientColor = elem->get<unsigned int>("selectorColorEnd");
		if (elem->has("selectorGradientType"))
			menu.Text.selectorGradientType = (elem->get<std::string>("selectorGradientType").compare("horizontal"));
	}

	elem = theme->getElement("menu", "menugroup", "menuGroup");
	if (elem)
	{
		menu.Group.visible = true;

		if (elem->has("fontPath") || elem->has("fontSize"))
			menu.Group.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), "true");
		if (elem->has("color"))
			menu.Group.color = elem->get<unsigned int>("color");
		if (elem->has("backgroundColor"))
			menu.Group.backgroundColor = elem->get<unsigned int>("backgroundColor");
		if (elem->has("separatorColor"))
			menu.Group.separatorColor = elem->get<unsigned int>("separatorColor");
		if (elem->has("lineSpacing"))
			menu.Group.lineSpacing = elem->get<float>("lineSpacing");
		if (elem->has("visible"))
			menu.Group.visible = elem->get<bool>("visible");

		if (elem->has("alignment"))
		{
			std::string str = elem->get<std::string>("alignment");
			if (str == "left")
				menu.Group.alignment = ALIGN_LEFT;
			else if (str == "center")
				menu.Group.alignment = ALIGN_CENTER;
			else if (str == "right")
				menu.Group.alignment = ALIGN_RIGHT;
		}
	}

	elem = theme->getElement("menu", "menubutton", "menuButton");
	if (elem)
	{
		if (elem->has("path"))
			menu.Button.path = elem->get<std::string>("path");
		if (elem->has("filledPath"))
			menu.Button.filledPath = elem->get<std::string>("filledPath");
		if (elem->has("cornerSize"))
			menu.Button.cornerSize = elem->get<Vector2f>("cornerSize");
	}

	elem = theme->getElement("menu", "menutextedit", "menuTextEdit");
	if (elem)
	{
		if (elem->has("active") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("active")))
			menu.Icons.textinput_ninepatch_active = elem->get<std::string>("active");
		if (elem->has("inactive") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("inactive")))
			menu.Icons.textinput_ninepatch = elem->get<std::string>("inactive");
	}

	elem = theme->getElement("menu", "menuswitch", "menuSwitch");
	if (elem)
	{
		if (elem->has("pathOn") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("pathOn")))
			menu.Icons.on = elem->get<std::string>("pathOn");
		if (elem->has("pathOff") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("pathOff")))
			menu.Icons.off = elem->get<std::string>("pathOff");
	}

	elem = theme->getElement("menu", "menuslider", "menuSlider");
	if (elem && elem->has("path") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("path")))
		menu.Icons.knob = elem->get<std::string>("path");
}
