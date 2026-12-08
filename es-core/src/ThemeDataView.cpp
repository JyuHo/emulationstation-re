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
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

// Custom views inherit from a standard view (basic, detailed, grid, video or
// carousel); the base type controls which components are created. The lookup
// helpers keep the legacy element names working for older themes.
std::string ThemeData::getCustomViewBaseType(const std::string& view)
{
	auto viewIt = mViews.find(view);
	if (viewIt != mViews.cend())
		return viewIt->second.baseType;

	return "";
}

std::string ThemeData::getViewDisplayName(const std::string& view)
{
	auto viewIt = mViews.find(view);
	if (viewIt != mViews.cend())
	{
		if (viewIt->second.displayName.empty())
			return _(view.c_str());

		return viewIt->second.displayName;
	}

	return view;
}

bool ThemeData::isCustomView(const std::string& view)
{
	auto viewIt = mViews.find(view);
	if (viewIt != mViews.cend())
		return viewIt->second.isCustomView;

	return false;
}

bool ThemeData::hasView(const std::string& view)
{
	auto viewIt = mViews.find(view);
	return (viewIt != mViews.cend());
}

ThemeData::ThemeView* ThemeData::getView(const std::string& view)
{
	auto viewIt = mViews.find(view);
	if (viewIt == mViews.cend())
		return nullptr;

	return &viewIt->second;
}

const ThemeData::ThemeElement* ThemeData::getElement(const std::string& view, const std::string& element, const std::string& expectedType) const
{
	auto viewIt = mViews.find(view);
	if (viewIt == mViews.cend())
		return nullptr;   // not found

	auto elemIt = viewIt->second.elements.find(element);
	if (elemIt == viewIt->second.elements.cend())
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

	auto viewIt = mViews.find(view);
	if (viewIt != mViews.cend())
	{
		for (auto& element : viewIt->second.elements)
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

std::vector<GuiComponent*> ThemeData::makeExtras(const std::shared_ptr<ThemeData>& theme, const std::string& view, Window* window, bool forceLoad, ExtraImportType type)
{
	std::vector<GuiComponent*> comps;

	auto viewIt = theme->mViews.find(view);
	if (viewIt == theme->mViews.cend())
		return comps;

	for (auto it = viewIt->second.orderedKeys.cbegin(); it != viewIt->second.orderedKeys.cend(); it++)
	{
		ThemeElement& elem = viewIt->second.elements.at(*it);
		if (elem.extra)
		{
			if (type != ExtraImportType::ALL_EXTRAS)
			{
				bool take = false;

				bool hasActivationStoryBoard = elem.mStoryBoards.size() > 0 && (elem.mStoryBoards.find("activate") != elem.mStoryBoards.cend() || elem.mStoryBoards.find("activateNext") != elem.mStoryBoards.cend() || elem.mStoryBoards.find("activatePrev") != elem.mStoryBoards.cend());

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
