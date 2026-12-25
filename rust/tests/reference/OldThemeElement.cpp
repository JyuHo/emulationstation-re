// The C++ code that es-utils/src/theme.rs replaced.
#include "OldThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "anim/ThemeStoryboard.h"
#include "es_rust_theme.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/HtmlColor.h"
#include "utils/Platform.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <unordered_set>
#include <utility>

static ThemeStoryboard* newStoryboard()
{
	EsThemeStoryboard storyboard{};
	storyboard.repeat = 1;
	return new ThemeStoryboard(storyboard);
}

static std::set<std::string> _autoExtraTypes{ "stackpanel", "container", "screenshader", "clock", "networkIcon", "webimage", "batteryText", "batteryIcon", "rectangle" };

void OldThemeData::parseElement(const Utils::Xml::Node& root, const std::map<std::string, ElementPropertyType>& typeMap, ThemeElement& element, ThemeView& view, bool overwrite)
{
	// OldThemeException error;
	// error.setFiles(mPaths);

	if (element.type.empty() || root.name() != "control")
		element.type = root.name();

	if (root.hasAttribute("extra"))
	{
		std::string extra = Utils::String::toLower(root.attribute("extra"));

		if (extra == "true")
			element.extra = 1;
		else if (extra == "static")
			element.extra = 2;

		if (element.extra && mPerGameOverrideTmp)
			element.extra = 3;   // Set as "Per-game" Extra
	}
	else if (element.extra == 0 && _autoExtraTypes.find(element.type) != _autoExtraTypes.cend())
	{
		element.extra = 1;
		/*
		// Automatically Set as extra if it's not a reserved name
		std::string name = root.attribute("name");
		if (_reservedNames.find(name) == _reservedNames.cend() && !Utils::String::startsWith(name, "md_") && !Utils::String::startsWith(name, "gridtile") && name.find(',') == std::string::npos)
		{
		    element.extra = 1;
		}*/
	}

	// Import properties from another control
	if (root.hasAttribute("importProperties"))
	{
		std::string imports = Utils::String::toLower(root.attribute("importProperties"));

		auto importIt = view.elements.find(imports);
		if (importIt != view.elements.cend())
		{
			for (const auto& prop : importIt->second.properties)
			{
				auto typeIt = typeMap.find(prop.first);
				if (typeIt != typeMap.cend())
					element.properties[prop.first] = prop.second;
			}

			for (const auto& sb : importIt->second.mStoryBoards)
			{
				// it used to lose the one that was there
				auto* copy = new ThemeStoryboard(*sb.second);
				delete std::exchange(element.mStoryBoards[sb.first], copy);
			}
		}
	}

	for (const auto& [name, value] : root.attributes())
	{
		if (name == "extra" || name == "name" || name == "ifSubset" || name == "lang" || name == "region" || name == "verticalScreen" || name == "tinyScreen" || name == "ifHelpPrompts" || name == "ifCheevos" || name == "if")
			continue;

		ElementPropertyType type = STRING;
		auto typeIt = typeMap.find(name);

		if (typeIt != typeMap.cend())
			type = typeIt->second;
		else if (!findPropertyFromBaseClass(root.name(), name, type))
			continue;

		if (!overwrite && element.properties.find(name) != element.properties.cend())
			continue;

		processElement(root, element, name, value, type);
	}

	for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
	{
		if (!parseFilterAttributes(node))
			continue;

		std::string name = node.name();

		ElementPropertyType type = STRING;

		auto typeIt = typeMap.find(name);

		bool foundType = (typeIt != typeMap.cend());

		if (!foundType && overwrite && root.name() == "control" && element.type != "control")
		{
			auto elemTypeIt = sElementMap.find(element.type);
			if (elemTypeIt != sElementMap.cend())
			{
				typeIt = elemTypeIt->second.find(name);
				foundType = typeIt != elemTypeIt->second.cend();
			}
		}

		if (element.type == "text" && name == "text" && foundType)
		{
			if (node.startsWithElement())
				foundType = false;
		}

		if (!foundType)
		{
			if (name == "storyboard")
			{
				if (!node.firstChild() && node.text().empty())
				{
					std::string eventName = node.attribute("event");

					auto sb = element.mStoryBoards.find(eventName);
					if (sb != element.mStoryBoards.cend())
					{
						delete sb->second;
						element.mStoryBoards.erase(eventName);
					}
				}
				else
				{
					auto storyBoard = newStoryboard();

					if (!readOldStoryboard(*storyBoard, node, typeMap, mPaths.size() ? Utils::FileSystem::getParent(mPaths.back()) : "", mVariables))
					{
						auto sb = element.mStoryBoards.find(storyBoard->eventName);
						if (sb != element.mStoryBoards.cend())
						{
							delete sb->second;
							element.mStoryBoards.erase(storyBoard->eventName);
						}

						LOG(LogWarning) << "Storyboard \"" << name << "\" has no <animation> items !";
						delete storyBoard;
					}
					else
					{
						auto sb = element.mStoryBoards.find(storyBoard->eventName);
						if (sb != element.mStoryBoards.cend())
							delete sb->second;

						element.mStoryBoards[storyBoard->eventName] = storyBoard;
						// LOG(LogInfo) << "Storyboard \"" << node.name() << "\"!";
					}
				}
				continue;
			}

			// Exception for menuIcons that can be extended
			if (element.type == "menuIcons")
				type = PATH;
			else if (name == "animate" && root.name() == "imagegrid")
			{
				// legacy name; the DOM is shared (ThemeFileCache), so it is not renamed in place
				name = "animateSelection";
				type = BOOLEAN;
			}
			else if (element.type == "shader" || element.type == "screenshader" || element.type == "menuShader" || element.type == "fadeShader")
			{
				// Child properties of shaders are to be added dynamically. They can't be described here as they are used for uniforms arguments, except "path"
				type = (name == "path") ? PATH : STRING;
			}
			else if ((name == "itemTemplate" && sSupportedItemTemplate.find(root.name()) != sSupportedItemTemplate.cend()) ||
			    (name == "groupTemplate" && root.name() == "imagegrid"))
			{
				if (!overwrite && element.properties.find(name) != element.properties.cend())
					continue;

				element.children.emplace_back(name, ThemeElement());
				std::pair<std::string, ThemeElement>& item = element.children.back();
				item.second.extra = 99;

				auto elemTypeIt = sElementMap.find("control");
				if (elemTypeIt != sElementMap.cend())
					parseElement(node, elemTypeIt->second, item.second, view, overwrite);

				continue;
			}
			else if (name == "shader" || ((name == "menuShader" || name == "fadeShader") && root.name() == "menuBackground"))
			{
				element.children.emplace_back(name, ThemeElement());
				std::pair<std::string, ThemeElement>& item = element.children.back();
				item.second.extra = 1;

				std::string text = node.text();
				if (!text.empty())
				{
					item.second.type = name;
					processElement(root, item.second, "path", text, PATH);
				}
				else
				{
					auto elemTypeIt = sElementMap.find("shader");
					if (elemTypeIt != sElementMap.cend())
						parseElement(node, elemTypeIt->second, item.second, view, overwrite);
				}

				continue;
			}
			else if (!findPropertyFromBaseClass(root.name(), name, type))
			{
				auto elemTypeIt = sElementMap.find(name);
				if (elemTypeIt == sElementMap.cend())
				{
					LOG(LogWarning) << "Unknown property : " << root.name() << "." << name;
					continue;
				}

				if (!parseFilterAttributes(node))
					continue;

				LOG(LogDebug) << "Processing child element \"" << name << "\" found in element " << root.name();

				const std::string elemKey = node.hasAttribute("name") ? node.attribute("name") : name;

				element.children.emplace_back(elemKey, ThemeElement());

				std::pair<std::string, ThemeElement>& item = element.children.back();
				item.second.extra = 1;
				parseElement(node, elemTypeIt->second, item.second, view, overwrite);
				continue;
			}
		}
		else
			type = typeIt->second;

		if (!overwrite && element.properties.find(name) != element.properties.cend())
			continue;

		processElement(root, element, name, node.text(), type);
	}
}

// Converts one theme attribute into the typed value stored in ThemeElement.
// Unknown/empty values keep the element default so a partial theme remains
// usable.
// Each attribute is converted with the type declared by the element map, so
// a theme cannot inject an unexpected value into a component. Colors accept
// the legacy HTML notation and normalized pairs are scaled by the screen size
// later, when the element is applied to a component.
void OldThemeData::processElement(const Utils::Xml::Node& root, ThemeElement& element, const std::string& name, const std::string& value, ElementPropertyType type)
{
	std::string str = resolvePlaceholders(value);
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
			Utils::Xml::Node parent = root.parent();

			if (!element.extra)
				LOG(LogWarning) << "random is only supported in extras";
			else if (element.type != "image" && element.type != "video")
				LOG(LogWarning) << "random is only supported in video or image elements";
			else if (parent.name() != "view" || parent.attribute("name") != "system")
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
		LOG(LogWarning) << "Unknown ElementPropertyType for \"" << root.attribute("name") << "\", property " << name;
		break;
	}
}

bool OldThemeData::findPropertyFromBaseClass(const std::string& typeName, const std::string& propertyName, ElementPropertyType& type)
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
