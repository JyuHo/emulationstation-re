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

ThemeData::ThemeMenu::ThemeMenu(ThemeData* theme)
{
	Title.font = Font::get(FONT_SIZE_LARGE, Font::getDefaultPath(), true);
	Footer.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Text.font = Font::get(FONT_SIZE_MEDIUM, Font::getDefaultPath(), true);
	TextSmall.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);
	Group.font = Font::get(FONT_SIZE_SMALL, Font::getDefaultPath(), true);

	auto elem = theme->getElement("menu", "menubg", "menuBackground");
	if (elem)
	{
		if (elem->has("path") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("path")))
			Background.path = elem->get<std::string>("path");

		if (elem->has("fadePath") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("fadePath")))
			Background.fadePath = elem->get<std::string>("fadePath");

		if (elem->has("color"))
		{
			Background.color = elem->get<unsigned int>("color");
			Background.centerColor = Background.color;
		}

		if (elem->has("centerColor"))
		{
			Background.centerColor = elem->get<unsigned int>("centerColor");
			if (!elem->has("color"))
				Background.color = Background.centerColor;
		}

		if (elem->has("cornerSize"))
			Background.cornerSize = elem->get<Vector2f>("cornerSize");

		if (elem->has("scrollbarColor"))
			Background.scrollbarColor = elem->get<unsigned int>("scrollbarColor");

		if (elem->has("scrollbarSize"))
			Background.scrollbarSize = elem->get<float>("scrollbarSize");

		if (elem->has("scrollbarCorner"))
			Background.scrollbarCorner = elem->get<float>("scrollbarCorner");

		if (elem->has("scrollbarAlignment"))
			Background.scrollbarAlignment = elem->get<std::string>("scrollbarAlignment");

		ThemeData::parseCustomShader(elem, &Background.shader, "fadeShader");
		ThemeData::parseCustomShader(elem, &Background.menuShader, "menuShader");
	}

	elem = theme->getElement("menu", "menutitle", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			Title.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_LARGE), true);
		if (elem->has("color"))
			Title.color = elem->get<unsigned int>("color");
		if (elem->has("selectorColor"))
			Title.selectorColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menufooter", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			Footer.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), true);
		if (elem->has("color"))
			Footer.color = elem->get<unsigned int>("color");
		if (elem->has("selectorColor"))
			Footer.selectorColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menugrid", "menuGrid");
	if (elem)
	{
		if (elem->has("separatorColor"))
		{
			Grid.hasSeparatorColor = true;
			Grid.separatorColor = elem->get<unsigned int>("separatorColor");
		}
	}

	elem = theme->getElement("menu", "menutextsmall", "menuTextSmall");
	if (elem)
	{
		Group.visible = true;

		if (elem->has("fontPath") || elem->has("fontSize"))
		{
			TextSmall.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), true);
			Group.font = TextSmall.font;
		}

		if (elem->has("color"))
		{
			TextSmall.color = elem->get<unsigned int>("color");
			Group.color = TextSmall.color;
		}

		if (elem->has("selectedColor"))
			Text.selectedColor = elem->get<unsigned int>("selectedColor");
		if (elem->has("selectorColor"))
			Text.selectedColor = elem->get<unsigned int>("selectorColor");
	}

	elem = theme->getElement("menu", "menutext", "menuText");
	if (elem)
	{
		if (elem->has("fontPath") || elem->has("fontSize"))
			Text.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_MEDIUM), true);

		if (elem->has("color"))
			Text.color = elem->get<unsigned int>("color");
		if (elem->has("separatorColor"))
		{
			Text.separatorColor = elem->get<unsigned int>("separatorColor");
			Group.separatorColor = Text.separatorColor;
		}
		if (elem->has("selectedColor"))
			Text.selectedColor = elem->get<unsigned int>("selectedColor");
		if (elem->has("selectorColor"))
		{
			Text.selectorColor = elem->get<unsigned int>("selectorColor");
			Text.selectorGradientColor = Text.selectorColor;
		}
		if (elem->has("selectorColorEnd"))
			Text.selectorGradientColor = elem->get<unsigned int>("selectorColorEnd");
		if (elem->has("selectorGradientType"))
			Text.selectorGradientType = (elem->get<std::string>("selectorGradientType").compare("horizontal"));
	}

	elem = theme->getElement("menu", "menugroup", "menuGroup");
	if (elem)
	{
		Group.visible = true;

		if (elem->has("fontPath") || elem->has("fontSize"))
			Group.font = Font::getFromTheme(elem, ThemeFlags::ALL, Font::get(FONT_SIZE_SMALL), "true");
		if (elem->has("color"))
			Group.color = elem->get<unsigned int>("color");
		if (elem->has("backgroundColor"))
			Group.backgroundColor = elem->get<unsigned int>("backgroundColor");
		if (elem->has("separatorColor"))
			Group.separatorColor = elem->get<unsigned int>("separatorColor");
		if (elem->has("lineSpacing"))
			Group.lineSpacing = elem->get<float>("lineSpacing");
		if (elem->has("visible"))
			Group.visible = elem->get<bool>("visible");

		if (elem->has("alignment"))
		{
			std::string str = elem->get<std::string>("alignment");
			if (str == "left")
				Group.alignment = ALIGN_LEFT;
			else if (str == "center")
				Group.alignment = ALIGN_CENTER;
			else if (str == "right")
				Group.alignment = ALIGN_RIGHT;
		}
	}

	elem = theme->getElement("menu", "menubutton", "menuButton");
	if (elem)
	{
		if (elem->has("path"))
			Button.path = elem->get<std::string>("path");
		if (elem->has("filledPath"))
			Button.filledPath = elem->get<std::string>("filledPath");
		if (elem->has("cornerSize"))
			Button.cornerSize = elem->get<Vector2f>("cornerSize");
	}

	elem = theme->getElement("menu", "menutextedit", "menuTextEdit");
	if (elem)
	{
		if (elem->has("active") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("active")))
			Icons.textinput_ninepatch_active = elem->get<std::string>("active");
		if (elem->has("inactive") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("inactive")))
			Icons.textinput_ninepatch = elem->get<std::string>("inactive");
	}

	elem = theme->getElement("menu", "menuswitch", "menuSwitch");
	if (elem)
	{
		if (elem->has("pathOn") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("pathOn")))
			Icons.on = elem->get<std::string>("pathOn");
		if (elem->has("pathOff") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("pathOff")))
			Icons.off = elem->get<std::string>("pathOff");
	}

	elem = theme->getElement("menu", "menuslider", "menuSlider");
	if (elem && elem->has("path") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("path")))
		Icons.knob = elem->get<std::string>("path");

	elem = theme->getElement("menu", "menuicons", "menuIcons");
	if (elem)
	{
		for (auto prop : elem->properties)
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
