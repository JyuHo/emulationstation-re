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

void ThemeData::parseTheme(const pugi::xml_node& root)
{
	if (root.attribute("defaultView"))
		mDefaultView = root.attribute("defaultView").as_string();

	if (root.attribute("defaultTransition"))
		mDefaultTransition = root.attribute("defaultTransition").as_string();

	if (mVersion <= 6)
	{
		// Unfortunately, recalbox does not do things in order, features have to be loaded after
		for (pugi::xml_node node = root.child("include"); node; node = node.next_sibling("include"))
			parseInclude(node);

		for (pugi::xml_node node = root.child("view"); node; node = node.next_sibling("view"))
			parseViewElement(node);

		for (pugi::xml_node node = root.child("customView"); node; node = node.next_sibling("customView"))
			parseCustomView(node, root);

		// Unfortunately, recalbox & retropie don't process elements in order, features have to be loaded last
		for (pugi::xml_node node = root.child("feature"); node; node = node.next_sibling("feature"))
			parseFeature(node);
	}
	else
	{
		parseSubsetsDefaults(root);

		for (pugi::xml_node node = root.first_child(); node; node = node.next_sibling())
		{
			if (!parseFilterAttributes(node))
				continue;

			std::string name = node.name();

			if (name == "include")
				parseInclude(node);
			else if (name == "view")
				parseViewElement(node);
			else if (name == "customView")
				parseCustomView(node, root);
			else if (name == "subset")
				parseSubsetElement(node);
			else if (name == "feature")
				parseFeature(node);
		}
	}
}

void ThemeData::parseViews(const pugi::xml_node& root)
{
	// ThemeException error;
	// error.setFiles(mPaths);

	// parse views
	for (pugi::xml_node node = root.child("view"); node; node = node.next_sibling("view"))
		parseViewElement(node);
}

void ThemeData::parseView(const pugi::xml_node& root, ThemeView& view, bool overwriteElements)
{
	// ThemeException error;
	// error.setFiles(mPaths);

	if (!parseFilterAttributes(root))
		return;

	if (root.attribute("extraTransition"))
		view.extraTransition = root.attribute("extraTransition").as_string();

	if (root.attribute("extraTransitionSpeed"))
		view.extraTransitionSpeed = Utils::String::toFloat(root.attribute("extraTransitionSpeed").as_string());

	if (root.attribute("extraTransitionDirection"))
		view.extraTransitionDirection = root.attribute("extraTransitionDirection").as_string();

	for (pugi::xml_node node = root.first_child(); node; node = node.next_sibling())
	{
		if (!node.attribute("name"))
		{
			// if (_autoExtraTypes.find(node.name()) == _autoExtraTypes.cend())
			{
				LOG(LogWarning) << "Element of type \"" << node.name() << "\" missing \"name\" attribute!";
				continue;
			}
			/*else
			{
			    static int _nExtraNameIndex = 0;

			    // If it's an automatic extra, then add fake temporary name
			    auto idx = _nExtraNameIndex++;
			    node.append_attribute("name").set_value(("extra" + std::to_string(idx)).c_str());
			}*/
		}

		auto elemTypeIt = sElementMap.find(node.name());
		if (elemTypeIt == sElementMap.cend())
		{
			LOG(LogWarning) << "Unknown element of type \"" << node.name() << "\"!";
			continue;
		}

		if (!parseFilterAttributes(node))
			continue;

		const char* delim = " \t\r\n,";
		const std::string nameAttr = node.attribute("name").as_string();
		size_t prevOff = nameAttr.find_first_not_of(delim, 0);
		size_t off = nameAttr.find_first_of(delim, prevOff);
		while (off != std::string::npos || prevOff != std::string::npos)
		{
			std::string elemKey = nameAttr.substr(prevOff, off - prevOff);
			prevOff = nameAttr.find_first_not_of(delim, off);
			off = nameAttr.find_first_of(delim, prevOff);

			parseElement(node, elemTypeIt->second,
			    view.elements.insert(std::pair<std::string, ThemeElement>(elemKey, ThemeElement())).first->second, view, overwriteElements);

			if (std::find(view.orderedKeys.cbegin(), view.orderedKeys.cend(), elemKey) == view.orderedKeys.cend())
				view.orderedKeys.push_back(elemKey);
		}
	}
}
