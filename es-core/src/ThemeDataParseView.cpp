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

// Since the version 7 of the format, a theme is read in the order of its file. The older themes were written for
// front-ends that read the includes first, then the views, and the features at the end
void ThemeData::parseTheme(const Utils::Xml::Node& root)
{
	if (root.hasAttribute("defaultView"))
		mDefaultView = root.attribute("defaultView");

	if (root.hasAttribute("defaultTransition"))
		mDefaultTransition = root.attribute("defaultTransition");

	if (mVersion <= 6)
	{
		// Unfortunately, recalbox does not do things in order, features have to be loaded after
		for (const auto& node : root.children("include"))
			parseInclude(node);

		for (const auto& node : root.children("view"))
			parseViewElement(node);

		for (const auto& node : root.children("customView"))
			parseCustomView(node, root);

		// Unfortunately, recalbox & retropie don't process elements in order, features have to be loaded last
		for (const auto& node : root.children("feature"))
			parseFeature(node);
	}
	else
	{
		parseSubsetsDefaults(root);

		for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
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

void ThemeData::parseViews(const Utils::Xml::Node& root)
{
	for (const auto& node : root.children("view"))
		parseViewElement(node);
}

// The name of an element can be a list, "logo, background": each one gets the same properties
void ThemeData::parseView(const Utils::Xml::Node& root, ThemeView& view, bool overwriteElements)
{
	if (!parseFilterAttributes(root))
		return;

	if (root.hasAttribute("extraTransition"))
		view.extraTransition = root.attribute("extraTransition");

	if (root.hasAttribute("extraTransitionSpeed"))
		view.extraTransitionSpeed = Utils::String::toFloat(root.attribute("extraTransitionSpeed"));

	if (root.hasAttribute("extraTransitionDirection"))
		view.extraTransitionDirection = root.attribute("extraTransitionDirection");

	for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
	{
		if (!node.hasAttribute("name"))
		{
			LOG(LogWarning) << "Element of type \"" << node.name() << "\" missing \"name\" attribute!";
			continue;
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
		const std::string nameAttr = node.attribute("name");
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
