#include "ThemeData.h"
#include "utils/XmlDocument.h"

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

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): theme parsing keeps legacy exception/static patterns
std::set<std::string> ThemeData::sSupportedItemTemplate{ "imagegrid", "carousel", "gamecarousel", "textlist" };
// NOLINTNEXTLINE(bugprone-throwing-static-initialization): theme parsing keeps legacy exception/static patterns
std::set<std::string> ThemeData::sSupportedViews{ "system", "basic", "detailed", "grid", "video", "gamecarousel", "menu", "screen", "splash" };
// NOLINTNEXTLINE(bugprone-throwing-static-initialization): theme parsing keeps legacy exception/static patterns
std::set<std::string> ThemeData::sSupportedFeatures{ "video", "carousel", "gamecarousel", "z-index", "visible", "manufacturer" };

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): theme parsing keeps legacy exception/static patterns
static std::set<std::string> _autoExtraTypes{ "stackpanel", "container", "screenshader", "clock", "networkIcon", "webimage", "batteryText", "batteryIcon", "rectangle" };

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): theme parsing keeps legacy exception/static patterns
std::map<std::string, std::string> ThemeData::sBaseClasses{
	{ "clock", "text" },
	{ "batteryText", "text" },
	{ "batteryIcon", "image" },
	{ "networkIcon", "image" },
	{ "webimage", "image" }
};

// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
std::map<std::string, std::map<std::string, ThemeData::ElementPropertyType>> ThemeData::sElementMap{
#include "ThemeDataElementMap.inc"
};

std::shared_ptr<ThemeData::ThemeMenu> ThemeData::mMenuTheme;
ThemeData* ThemeData::mDefaultTheme = nullptr;

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

// Theme data root.
//
// The static maps describe the supported views, item templates, features and
// base classes. They are immutable after startup, which keeps theme parsing
// allocation-free and makes the supported set easy to audit. The element map
// itself lives in ThemeDataElementMap.inc because it is pure data.
//
// Placeholders are resolved through the theme variable table; the table is
// populated by parseVariable(s) before any element uses it.
std::string ThemeData::resolvePlaceholders(const std::string& text)
{
	return mVariables.resolvePlaceholders(text);
}

ThemeData::ThemeData(bool temporary)
{
	mPerGameOverrideTmp = false;
	mVersion = 0;

	if (temporary)
		return;

	mColorset = Settings::getInstance()->getString("ThemeColorSet");
	mIconset = Settings::getInstance()->getString("ThemeIconSet");
	mMenu = Settings::getInstance()->getString("ThemeMenu");
	mSystemview = Settings::getInstance()->getString("ThemeSystemView");
	mGamelistview = Settings::getInstance()->getString("ThemeGamelistView");
	mRegion = Settings::getInstance()->getString("ThemeRegionName");
	if (mRegion.empty())
		mRegion = "eu";

	std::string language = SystemConf::getInstance()->get("system.language");

	mLangAndRegion = language;
	if (mLangAndRegion.empty())
		mLangAndRegion = "en";

	if (!language.empty())
	{
		auto shortNameDivider = language.find('_');
		if (shortNameDivider != std::string::npos)
			language = Utils::String::toLower(language.substr(0, shortNameDivider));
	}

	if (language.empty())
		language = "en";

	mLanguage = Utils::String::toLower(language);
}

// The cache keeps the parsed document, not the text: every system that includes
// the same file (the theme's shared views, colors, fonts) reuses one DOM
// instead of parsing it again. The documents are read-only, as the threads
// that load the systems read them at the same time: a parser that needs to
// change a node works on a copy (see parseSubsetElement). A file that does not
// parse is not cached, so its error comes back on each load, as before. The
// lock covers the lookup and the first parse.
std::shared_ptr<const Utils::Xml::Document> ThemeFileCache::getParsedXmlDocument(const std::string& path)
{
	std::lock_guard<std::mutex> lock(_lock);
	auto cached = _cache.find(path);
	if (cached != _cache.end())
		return cached->second;

	const std::string xml = Utils::FileSystem::readAllText(path);
	auto document = std::make_shared<Utils::Xml::Document>();
	std::string error;
	if (document->parse(xml, error))
		_cache.emplace(path, document);

	return document;
}

void ThemeFileCache::clear()
{
	std::lock_guard<std::mutex> lock(_lock);
	_cache.clear();
}

const std::shared_ptr<ThemeData::ThemeMenu>& ThemeData::getMenuTheme()
{
	if (mMenuTheme == nullptr)
	{
		if (mDefaultTheme != nullptr)
			mMenuTheme = std::shared_ptr<ThemeData::ThemeMenu>(new ThemeMenu(mDefaultTheme));
		else
		{
			auto emptyData = ThemeData();
			mMenuTheme = std::shared_ptr<ThemeData::ThemeMenu>(new ThemeMenu(&emptyData));
		}
	}

	return mMenuTheme;
}

const std::shared_ptr<ThemeData>& ThemeData::getDefault()
{
	static std::shared_ptr<ThemeData> theme = nullptr;
	if (theme == nullptr)
	{
		theme = std::shared_ptr<ThemeData>(new ThemeData());

		const std::string path = Paths::getConfigPath() + "/es_theme_default.xml";
		if (Utils::FileSystem::exists(path))
		{
			try
			{
				std::map<std::string, std::string> emptyMap;
				theme->loadFile("", emptyMap, path);
			}
			catch (ThemeException& e)
			{
				LOG(LogError) << e.what();
				theme = std::shared_ptr<ThemeData>(new ThemeData());   // reset to empty
			}
		}
	}

	return theme;
}

void ThemeData::setDefaultTheme(ThemeData* theme)
{
	mDefaultTheme = theme;
	mMenuTheme = nullptr;
};

// NOLINTNEXTLINE(performance-unnecessary-value-param): theme parsing keeps legacy exception/static patterns
bool ThemeData::ThemeView::isOfType(const std::string type)
{
	return baseType == type || std::find(baseTypes.cbegin(), baseTypes.cend(), type) != baseTypes.cend();
}

ThemeData::ThemeElement::ThemeElement(const ThemeElement& src)
{
	extra = src.extra;
	type = src.type;
	properties = src.properties;
	children = src.children;

	for (const auto& sb : src.mStoryBoards)
		mStoryBoards[sb.first] = new ThemeStoryboard(*sb.second);
}

ThemeData::ThemeElement::~ThemeElement()
{
	for (const auto& sb : mStoryBoards)
		delete sb.second;

	mStoryBoards.clear();
}
