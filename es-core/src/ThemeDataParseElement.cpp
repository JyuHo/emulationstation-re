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

void ThemeData::parseElement(const Utils::Xml::Node& root, const std::map<std::string, ElementPropertyType>& typeMap, ThemeElement& element, ThemeView& view, bool overwrite)
{
	// ThemeException error;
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
				element.mStoryBoards[sb.first] = new ThemeStoryboard(*sb.second);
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
					auto storyBoard = new ThemeStoryboard();

					if (!storyBoard->fromXmlNode(node, typeMap, mPaths.size() ? Utils::FileSystem::getParent(mPaths.back()) : "", mVariables))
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
