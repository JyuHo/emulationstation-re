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
std::string ThemeData::resolvePlaceholders(const char* in)
{
	return mVariables.resolvePlaceholders(in);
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

ThemeFileCache* ThemeFileCache::_instance;

std::string& ThemeFileCache::getXmlDocument(const std::string& path)
{
	std::unique_lock<std::mutex> lock(_lock);

	auto it = _cache.find(path);
	if (it != _cache.cend())
		return it->second;
	/*
	pugi::xml_document* doc = new pugi::xml_document();
	pugi::xml_parse_result res = doc->load_file(WINSTRINGW(path).c_str());
	if (!res)
	{
	    ThemeException error;
	    throw error << "XML parsing error: \n    " << res.description();
	}
	*/
	_cache[path] = Utils::FileSystem::readAllText(path);
	std::string& buffer = _cache[path];
	return buffer;
}

void ThemeFileCache::clear()
{
	std::unique_lock<std::mutex> lock(_lock);

	//	for (auto& item : _cache)
	//		delete item.second;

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
