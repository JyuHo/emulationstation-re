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
#include "es_rust_theme_view.h"
#include "utils/RustText.h"

static void translateView(void* /*context*/, EsText view, void* out, EsAppend append)
{
	const std::string translated = _(Utils::RustText::text(view).c_str());
	append(out, reinterpret_cast<const uint8_t*>(translated.data()), translated.size());
}

// Custom views inherit from a standard view (basic, detailed, grid, video or
// carousel); the base type controls which components are created. The lookup
// helpers keep the legacy element names working for older themes.
std::string ThemeData::getCustomViewBaseType(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	std::string ret;
	es_theme_view_base_type(themeView != nullptr, themeView != nullptr ? Utils::RustText::view(themeView->baseType) : EsText{}, &ret, Utils::RustText::append);
	return ret;
}

std::string ThemeData::getViewDisplayName(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	std::string ret;
	es_theme_view_display_name(themeView != nullptr, Utils::RustText::view(view), themeView != nullptr ? Utils::RustText::view(themeView->displayName) : EsText{}, nullptr, translateView, &ret, Utils::RustText::append);
	return ret;
}

bool ThemeData::isCustomView(const std::string& view)
{
	const ThemeView* themeView = getView(view);
	return es_theme_view_is_custom(themeView != nullptr, themeView != nullptr && themeView->isCustomView);
}

const ThemeData::ThemeElement* ThemeData::getElement(const std::string& view, const std::string& element, const std::string& expectedType) const
{
	const ThemeView* themeView = getView(view);
	if (themeView == nullptr)
		return nullptr;

	auto elemIt = themeView->elements.find(element);
	const ThemeElement* elem = elemIt == themeView->elements.cend() ? nullptr : &elemIt->second;
	const EsThemeElementOutcome outcome = es_theme_element_lookup(elem != nullptr, elem != nullptr ? Utils::RustText::view(elem->type) : EsText{}, Utils::RustText::view(expectedType));
	if (outcome == EsThemeElementOutcome::Mismatch)
		LOG(LogWarning) << " requested mismatched theme type for [" << view << "." << element << "] - expected \""
		                << expectedType << "\", got \"" << elem->type << "\"";
	return outcome == EsThemeElementOutcome::Match ? elem : nullptr;
}

const std::vector<std::string> ThemeData::getElementNames(const std::string& view, const std::string& expectedType) const
{
	std::vector<std::string> ret;

	const ThemeView* themeView = getView(view);
	if (themeView != nullptr)
	{
		for (auto& element : themeView->elements)
			if (es_theme_type_matches(Utils::RustText::view(element.second.type), Utils::RustText::view(expectedType)))
				ret.push_back(element.first);
	}

	return ret;
}

GuiComponent* ThemeData::createExtraComponent(Window* window, const ThemeElement& elem, bool forceLoad)
{
	GuiComponent* comp = nullptr;

	switch (es_theme_component_kind(Utils::RustText::view(elem.type)))
	{
	case EsThemeComponentKind::Component:
		comp = new GuiComponent(window);
		break;
	case EsThemeComponentKind::Image:
		comp = new ImageComponent(window, forceLoad);
		break;
	case EsThemeComponentKind::Text:
		comp = new TextComponent(window);
		break;
	case EsThemeComponentKind::NinePatch:
		comp = new NinePatchComponent(window);
		break;
	case EsThemeComponentKind::Video:
		comp = new VideoVlcComponent(window);
		break;
	case EsThemeComponentKind::ScreenShader:
		comp = new PostProcessShaderComponent(window);
		break;
	case EsThemeComponentKind::StackPanel:
		comp = new StackPanelComponent(window);
		break;
	case EsThemeComponentKind::Clock:
		comp = new ClockComponent(window);
		break;
	case EsThemeComponentKind::NetworkIcon:
		comp = new NetworkIconComponent(window);
		break;
	case EsThemeComponentKind::BatteryIcon:
		comp = new BatteryIconComponent(window);
		break;
	case EsThemeComponentKind::BatteryText:
		comp = new BatteryTextComponent(window);
		break;
	case EsThemeComponentKind::WebImage:
		comp = new WebImageComponent(window);
		break;
	case EsThemeComponentKind::Rating:
		comp = new RatingComponent(window);
		break;
	case EsThemeComponentKind::Rectangle:
		comp = new RectangleComponent(window);
		break;
	default:
		break;
	}

	if (comp != nullptr)
	{
		comp->setExtraType((ExtraType)elem.extra);
		comp->setDefaultZIndex(10);
	}

	return comp;
}

static bool hasStoryboard(const void* element, EsText event)
{
	const ThemeElement& elem = *static_cast<const ThemeElement*>(element);
	return es_storyboards_have(elem.storyboards.get(), event, {});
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
		if (!es_theme_extra_included(elem.extra, static_cast<uint32_t>(type), &elem, hasStoryboard))
			continue;

		GuiComponent* comp = createExtraComponent(window, elem, forceLoad);
		if (comp != nullptr)
		{
			comp->setTag((*it).c_str());
			comp->setDefaultZIndex(10);
			comp->applyTheme(theme, view, *it, ThemeFlags::ALL);
			comps.push_back(comp);
		}
	}

	return comps;
}
