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

void ThemeData::parseCustomViewBaseClass(const Utils::Xml::Node& root, ThemeView& view, const std::string& baseClass)
{
	auto baseviewit = mViews.find(baseClass);
	if (baseviewit == mViews.cend())
		return;

	// Avoid recursion
	if (std::find(view.baseTypes.cbegin(), view.baseTypes.cend(), baseClass) != view.baseTypes.cend())
		return;

	view.baseType = baseClass;
	view.baseTypes.push_back(baseClass);

	ThemeView& baseView = baseviewit->second;
	if (!baseView.baseType.empty())
		parseCustomViewBaseClass(root, view, baseView.baseType);

	std::unordered_set<std::string> existingKeys(view.orderedKeys.begin(), view.orderedKeys.end());

	for (auto& element : baseView.elements)
	{
		view.elements.erase(element.first);
		view.elements.insert(std::pair<std::string, ThemeElement>(element.first, element.second));

		if (existingKeys.find(element.first) == existingKeys.cend())
		{
			view.orderedKeys.push_back(element.first);
			existingKeys.insert(element.first);
		}
	}
}

void ThemeData::parseCustomView(const Utils::Xml::Node& node, const Utils::Xml::Node& root)
{
	if (!node.hasAttribute("name"))
		return;

	if (!parseFilterAttributes(node))
		return;

	std::string viewKey = node.attribute("name");
	std::string inherits = node.attribute("inherits");

	if (viewKey.find(',') != std::string::npos && inherits.empty())
	{
		for (const auto& name : Utils::String::split(viewKey, ','))
		{
			std::string trim = Utils::String::trim(name);
			if (mViews.find(trim) != mViews.cend())
			{
				ThemeView& view = mViews.insert(trim, ThemeView()).first->second;

				if (node.hasAttribute("displayName"))
					view.displayName = resolvePlaceholders(node.attribute("displayName"));

				parseView(node, view);
			}
		}

		return;
	}

	ThemeView& view = mViews.insert(viewKey, ThemeView()).first->second;

	if (node.hasAttribute("displayName"))
		view.displayName = resolvePlaceholders(node.attribute("displayName"));
	else if (view.displayName.empty())
		view.displayName = viewKey;

	view.isCustomView = true;

	if (!inherits.empty())
		parseCustomViewBaseClass(root, view, inherits);

	parseView(node, view);
}
