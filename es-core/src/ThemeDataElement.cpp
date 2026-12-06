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
static std::set<std::string> _autoExtraTypes{ "stackpanel", "container", "screenshader", "clock", "networkIcon", "webimage", "batteryText", "batteryIcon", "rectangle" };

// Converts one theme attribute into the typed value stored in ThemeElement.
// Unknown/empty values keep the element default so a partial theme remains
// usable.
// Each attribute is converted with the type declared by the element map, so
// a theme cannot inject an unexpected value into a component. Colors accept
// the legacy HTML notation and normalized pairs are scaled by the screen size
// later, when the element is applied to a component.
void ThemeData::processElement(const pugi::xml_node& root, ThemeElement& element, const std::string& name, const std::string& value, ElementPropertyType type)
{
	std::string str = resolvePlaceholders(value.c_str());
	if (str.find('$') != std::string::npos)
		str = resolveSystemVariable(mSystemThemeFolder, str);

	switch (type)
	{
	case STRING:
		if (str.find('{') != std::string::npos && str.find(':') != std::string::npos && str.find('}') != std::string::npos)
			element.properties[name + "_binding"] = str;
		else
		{
			element.properties.erase(name + "_binding");
			element.properties[name] = str;
		}

		break;

	case FLOAT:
		if (str.find('{') != std::string::npos && str.find(':') != std::string::npos && str.find('}') != std::string::npos)
			element.properties[name + "_binding"] = str;
		else
		{
			element.properties.erase(name + "_binding");
			element.properties[name] = Utils::String::toFloat(str);
		}

		break;

	case NORMALIZED_RECT:
		element.properties[name] = Vector4f::parseString(str);
		break;

	case NORMALIZED_PAIR:
		element.properties[name] = Vector2f::parseString(str);
		break;

	case COLOR:
		if (str.find('{') != std::string::npos && str.find(':') != std::string::npos && str.find('}') != std::string::npos)
			element.properties[name + "_binding"] = str;
		else
		{
			element.properties.erase(name + "_binding");
			element.properties[name] = Utils::HtmlColor::parse(str);
		}

		break;

	case BOOLEAN:
		if (str.find('{') != std::string::npos && str.find(':') != std::string::npos && str.find('}') != std::string::npos)
		{
			element.properties[name + "_binding"] = str;
			element.properties[name] = true;
		}
		else
		{
			element.properties.erase(name + "_binding");
			element.properties[name] = Utils::String::toBoolean(str);
		}

		break;

	case PATH:
	{
		if (str.empty())
			break;

		std::string path = Utils::FileSystem::resolveRelativePath(str, Utils::FileSystem::getParent(mPaths.back()), true);

		if (Utils::String::startsWith(path, "{random"))
		{
			pugi::xml_node parent = root.parent();

			if (!element.extra)
				LOG(LogWarning) << "random is only supported in extras";
			else if (element.type != "image" && element.type != "video")
				LOG(LogWarning) << "random is only supported in video or image elements";
			else if (std::string(parent.name()) != "view" || std::string(parent.attribute("name").as_string()) != "system")
				LOG(LogWarning) << "random is only supported in systemview";
			else if (element.type == "video" && path != "{random}")
				LOG(LogWarning) << "video element only supports {random} element";
			else if (element.type == "image" && path != "{random}" && path != "{random:thumbnail}" && path != "{random:marquee}" && path != "{random:image}" && path != "{random:fanart}" && path != "{random:titleshot}")
				LOG(LogWarning) << "unknow random element " << path;
			else
				element.properties[name] = path;

			break;
		}

		if (path[0] == '/')
		{
			path = Utils::String::replace(path,
			    "/recalbox/share_init/system/.emulationstation/themes",
			    Paths::getUserThemesPath());
		}

		if (path == "none")
		{
			if (element.properties.find(name) != element.properties.cend())
				element.properties.erase(name);
		}
		else
		{
			// Allow variables in the form "{game:image}"
			if (path.find('{') != std::string::npos && path.find(':') != std::string::npos && path.find('}') != std::string::npos)
			{
				element.properties[name + "_binding"] = path;
				element.properties[name] = path;
				break;
			}
			else
				element.properties.erase(name + "_binding");

			if (ResourceManager::getInstance()->fileExists(path))
			{
				element.properties[name] = path;
				break;
			}
			else if ((str[0] == '.' || str[0] == '~') && mPaths.size() > 1)
			{
				std::string rootPath = Utils::FileSystem::resolveRelativePath(str, Utils::FileSystem::getParent(mPaths.front()), true);
				if (rootPath != path && ResourceManager::getInstance()->fileExists(rootPath))
				{
					element.properties[name] = rootPath;
					break;
				}
			}

			LOG(LogDebug) << "Warning : could not find file \"" << value << "\" " << "(which resolved to \"" << path << "\") ";
		}

		break;
	}

	default:
		LOG(LogWarning) << "Unknown ElementPropertyType for \"" << root.attribute("name").as_string() << "\", property " << name;
		break;
	}
}

bool ThemeData::findPropertyFromBaseClass(const std::string& typeName, const std::string& propertyName, ElementPropertyType& type)
{
	auto baseClassIt = sBaseClasses.find(typeName);
	if (baseClassIt == sBaseClasses.cend())
		return false;

	auto ctrlElements = sElementMap.find(baseClassIt->second);
	if (ctrlElements == sElementMap.cend())
		return findPropertyFromBaseClass(baseClassIt->second, propertyName, type);

	auto it = ctrlElements->second.find(propertyName);
	if (it != ctrlElements->second.cend())
	{
		type = it->second;
		return true;
	}

	return findPropertyFromBaseClass(baseClassIt->second, propertyName, type);
}

/*
static std::set<std::string> _reservedNames =
{
    "clock", "folderpath",
    "logoText", "logo",
    "gamecarouselLogoText", "gamecarouselLogo",
    "systemInfo",
    "background",
};*/
