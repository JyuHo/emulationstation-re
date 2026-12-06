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

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

std::shared_ptr<ThemeData> ThemeData::clone(const std::string& viewName)
{
	auto theme = std::make_shared<ThemeData>();
	theme->mVersion = mVersion;
	theme->mDefaultView = mDefaultView;
	theme->mDefaultTransition = mDefaultTransition;
	theme->mVariables = mVariables;
	theme->mSubsets = mSubsets;
	theme->mColorset = mColorset;
	theme->mIconset = mIconset;
	theme->mMenu = mMenu;
	theme->mSystemview = mSystemview;
	theme->mGamelistview = mGamelistview;
	theme->mSystemThemeFolder = mSystemThemeFolder;
	theme->mLanguage = mLanguage;
	theme->mLangAndRegion = mLangAndRegion;
	theme->mRegion = mRegion;

	if (!viewName.empty())
	{
		auto view = mViews.find(viewName);
		if (view != mViews.cend())
			theme->mViews.insert(viewName, view->second);
	}
	else
		theme->mViews = mViews;

	return theme;
}

bool ThemeData::appendFile(const std::string& path, bool perGameOverride)
{
	mPaths.push_back(path);
	mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	pugi::xml_document includeDoc;

	try
	{
		const std::string& xmlData = ThemeFileCache::getInstance().getXmlDocument(path);
		includeDoc.load_buffer(xmlData.c_str(), xmlData.size());
	}
	catch (ThemeException& e)
	{
		mPaths.pop_back();

		if (mPaths.size())
			mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

		LOG(LogWarning) << "Error parsing file: \"" << path;
		return false;
	}

	/*
	pugi::xml_parse_result result = includeDoc.load_file(WINSTRINGW(path).c_str());
	if (!result)
	{
	    mPaths.pop_back();

	    if (mPaths.size())
	        mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	    LOG(LogWarning) << "Error parsing file: \n    " << result.description() << "    from included file \"" << path << "\":\n    ";
	    return false;
	}
	*/

	pugi::xml_node theme = includeDoc.child("theme");
	if (!theme)
	{
		mPaths.pop_back();

		if (mPaths.size())
			mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

		LOG(LogWarning) << "Missing <theme> tag!" << "    from included file \"" << path << "\":\n    ";
		return false;
	}

	mPerGameOverrideTmp = perGameOverride;

	parseVariables(theme);
	parseTheme(theme);

	mPerGameOverrideTmp = false;

	mPaths.pop_back();

	if (mPaths.size())
		mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	return true;
}

bool ThemeData::parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type)
{
	if (pShader == nullptr)
		return false;

	pShader->path = "";
	pShader->parameters.clear();

	for (const auto& child : elem->children)
	{
		if (child.second.type == type && child.second.has("path"))
		{
			auto path = child.second.get<std::string>("path");
			if (!path.empty())   // ResourceManager::getInstance()->fileExists(path))
			{
				pShader->path = path;

				for (const auto& prop : child.second.properties)
				{
					if (prop.first == "pos" || prop.first == "path" || prop.first == "size" || prop.first == "zIndex")
						continue;

					if (prop.second.type != ThemeData::ThemeElement::Property::PropertyType::String)
						continue;

					pShader->parameters[prop.first] = prop.second.s;

					if (prop.first != "enabled_binding" && prop.first.find("_binding") != std::string::npos)
						pShader->parameters[Utils::String::replace(prop.first, "_binding", "")] = "";
				}
			}
		}
	}

	return !pShader->path.empty();
}

void ThemeData::applySelfTheme(GuiComponent* comp, const ThemeElement& elem)
{
	auto theme = std::make_shared<ThemeData>(true);

	ThemeView& view = theme->mViews.insert("default", ThemeView()).first->second;
	auto element = view.elements.insert(std::pair<std::string, ThemeElement>("default", elem));

	comp->applyTheme(theme, "default", "default", ThemeFlags::ALL);

	// Clear storyboard or they'll be deleted as we use a temporary fake theme...
	element.first->second.mStoryBoards.clear();
}
