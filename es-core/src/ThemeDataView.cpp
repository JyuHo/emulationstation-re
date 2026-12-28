// View and element lookup.
//
// Resolves views and elements by name, including custom view base classes and
// the legacy element aliases, and creates the extra components declared by a
// theme.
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
#include <unordered_set>
#include "es_rust_storyboards.h"
#include "utils/RustText.h"

// Custom views inherit from a standard view (basic, detailed, grid, video or
// carousel); the base type controls which components are created. The lookup
// helpers keep the legacy element names working for older themes.
std::string ThemeData::getCustomViewBaseType(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	if (themeView != nullptr)
		return themeView->baseType;

	return "";
}

std::string ThemeData::getViewDisplayName(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	if (themeView != nullptr)
	{
		if (themeView->displayName.empty())
			return _(view.c_str());

		return themeView->displayName;
	}

	return view;
}

bool ThemeData::isCustomView(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	if (themeView != nullptr)
		return themeView->isCustomView;

	return false;
}

const ThemeData::ThemeElement* ThemeData::getElement(const std::string& view, const std::string& element, const std::string& expectedType) const
{
	const ThemeView* themeView = getView(view);
	if (themeView == nullptr)
		return nullptr;   // not found

	auto elemIt = themeView->elements.find(element);
	if (elemIt == themeView->elements.cend())
		return nullptr;

	if (elemIt->second.type != expectedType && !expectedType.empty())
	{
		LOG(LogWarning) << " requested mismatched theme type for [" << view << "." << element << "] - expected \""
		                << expectedType << "\", got \"" << elemIt->second.type << "\"";
		return nullptr;
	}

	return &elemIt->second;
}

const std::vector<std::string> ThemeData::getElementNames(const std::string& view, const std::string& expectedType) const
{
	std::vector<std::string> ret;

	const ThemeView* themeView = getView(view);
	if (themeView != nullptr)
	{
		for (auto& element : themeView->elements)
			if (element.second.type == expectedType)
				ret.push_back(element.first);
	}

	return ret;
}

GuiComponent* ThemeData::createExtraComponent(Window* window, const ThemeElement& elem, bool forceLoad)
{
	GuiComponent* comp = nullptr;

	if (elem.type == "container" || elem.type == "control")
		comp = new GuiComponent(window);
	else if (elem.type == "image")
		comp = new ImageComponent(window, forceLoad);
	else if (elem.type == "text")
		comp = new TextComponent(window);
	else if (elem.type == "ninepatch")
		comp = new NinePatchComponent(window);
	else if (elem.type == "video")
		comp = new VideoVlcComponent(window);
	else if (elem.type == "screenshader")
		comp = new PostProcessShaderComponent(window);
	else if (elem.type == "stackpanel")
		comp = new StackPanelComponent(window);
	else if (elem.type == "clock")
		comp = new ClockComponent(window);
	else if (elem.type == "networkIcon")
		comp = new NetworkIconComponent(window);
	else if (elem.type == "batteryIcon")
		comp = new BatteryIconComponent(window);
	else if (elem.type == "batteryText")
		comp = new BatteryTextComponent(window);
	else if (elem.type == "webimage")
		comp = new WebImageComponent(window);
	else if (elem.type == "rating")
		comp = new RatingComponent(window);
	else if (elem.type == "rectangle")
		comp = new RectangleComponent(window);

	if (comp != nullptr)
	{
		comp->setExtraType((ExtraType)elem.extra);
		comp->setDefaultZIndex(10);
	}

	return comp;
}

static bool hasStoryboard(const ThemeElement& element, const std::string& event)
{
	return es_storyboards_have(element.storyboards.get(), Utils::RustText::view(event), {});
}

std::vector<GuiComponent*> ThemeData::makeExtras(const std::shared_ptr<ThemeData>& theme, const std::string& view, Window* window, bool forceLoad, ExtraImportType type)
{
	std::vector<GuiComponent*> comps;

	const ThemeView* themeView = theme->getView(view);
	if (themeView == nullptr)
		return comps;

	for (auto it = themeView->orderedKeys.cbegin(); it != themeView->orderedKeys.cend(); it++)
	{
		const ThemeElement& elem = themeView->elements.at(*it);
		if (elem.extra)
		{
			if (type != ExtraImportType::ALL_EXTRAS)
			{
				bool take = false;

				const bool hasActivationStoryBoard = hasStoryboard(elem, "activate") || hasStoryboard(elem, "activateNext") || hasStoryboard(elem, "activatePrev");

				if ((type & ExtraImportType::WITH_ACTIVATESTORYBOARD) == ExtraImportType::WITH_ACTIVATESTORYBOARD && hasActivationStoryBoard)
					take = true;

				if ((type & ExtraImportType::WITHOUT_ACTIVATESTORYBOARD) == ExtraImportType::WITHOUT_ACTIVATESTORYBOARD && !hasActivationStoryBoard)
					take = true;

				if ((type & ExtraImportType::PERGAMEEXTRAS) == ExtraImportType::PERGAMEEXTRAS && elem.extra == 3)
					take = true;

				if (!take)
					continue;
			}

			GuiComponent* comp = createExtraComponent(window, elem, forceLoad);
			if (comp != nullptr)
			{
				comp->setTag((*it).c_str());
				comp->setDefaultZIndex(10);
				comp->applyTheme(theme, view, *it, ThemeFlags::ALL);
				comps.push_back(comp);
			}
		}
	}

	return comps;
}
