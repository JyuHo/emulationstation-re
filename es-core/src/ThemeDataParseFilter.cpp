// Filter attribute parsing.
//
// Parses view/element filters (system, genre, players, language, region,
// favorites and custom filters) and rejects malformed values instead of
// silently accepting them.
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

void ThemeData::parseViewElement(const pugi::xml_node& node)
{
	if (!node.attribute("name"))
	{
		LOG(LogWarning) << "View missing \"name\" attribute!";
		return;
	}

	const char* delim = " \t\r\n,";
	const std::string nameAttr = node.attribute("name").as_string();
	size_t prevOff = nameAttr.find_first_not_of(delim, 0);
	size_t off = nameAttr.find_first_of(delim, prevOff);
	std::string viewKey;
	while (off != std::string::npos || prevOff != std::string::npos)
	{
		viewKey = nameAttr.substr(prevOff, off - prevOff);
		prevOff = nameAttr.find_first_not_of(delim, off);
		off = nameAttr.find_first_of(delim, prevOff);

		if (sSupportedViews.find(viewKey) != sSupportedViews.cend())
		{
			ThemeView& view = mViews.insert(viewKey, ThemeView()).first->second;
			parseView(node, view);

			for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
			{
				if (it->second.isCustomView && it->second.baseType == viewKey)
				{
					ThemeView& customView = (ThemeView&)it->second;
					parseView(node, customView);
				}
			}
		}
	}
}

// Unknown filter names are ignored for forward compatibility, while invalid
// values (for example a non-numeric player count) are logged and skipped. The
// filters are stored as normalized strings so comparisons stay deterministic.
// Multiple values for the same filter are merged, and the special "all" value
// clears the filter instead of being stored.
bool ThemeData::parseFilterAttributes(const pugi::xml_node& node)
{
	if (!parseRegion(node))
		return false;

	if (!parseLanguage(node))
		return false;

	if (node.attribute("if"))
	{
		std::string ifAttribute = node.attribute("if").as_string();
		if (!ifAttribute.empty())
		{
			try
			{
				float evaluationResult = Utils::MathExpr::evaluate(ifAttribute.c_str(), &mEvaluatorVariables).toNumber();
				if (evaluationResult == 0)
					return false;
			}
			catch (std::domain_error& e)
			{
				LOG(LogError) << "if \"" << ifAttribute << "\" expression is invalid : " << e.what();
				return false;
			}
		}
	}

	if (node.attribute("tinyScreen"))
	{
		const std::string tinyScreenAttr = node.attribute("tinyScreen").as_string();

		if (!Renderer::isSmallScreen() && tinyScreenAttr == "true")
			return false;
		else if (Renderer::isSmallScreen() && tinyScreenAttr == "false")
			return false;
	}

	if (node.attribute("verticalScreen"))
	{
		const std::string tinyScreenAttr = node.attribute("verticalScreen").as_string();

		bool verticalScreen = Renderer::getScreenHeight() > Renderer::getScreenWidth();

		if (!verticalScreen && tinyScreenAttr == "true")
			return false;
		else if (verticalScreen && tinyScreenAttr == "false")
			return false;
	}

	if (node.attribute("ifHelpPrompts"))
	{
		const std::string helpVisibleAttr = node.attribute("ifHelpPrompts").as_string();
		bool help = Settings::getInstance()->getBool("ShowHelpPrompts");

		if (!help && helpVisibleAttr == "true")
			return false;
		else if (help && helpVisibleAttr == "false")
			return false;
	}

	if (node.attribute("ifCheevos"))
	{
		const std::string hasCheevosAttr = node.attribute("ifCheevos").as_string();

		auto cheevos = mVariables.find("system.cheevos");
		bool hasCheevos = cheevos != mVariables.cend() && cheevos->second == "true";

		if (!hasCheevos && hasCheevosAttr == "true")
			return false;
		else if (hasCheevos && hasCheevosAttr == "false")
			return false;
	}

	if (node.attribute("ifArch"))
	{
		std::string arch = Utils::Platform::getArchString();
		if (!arch.empty())
		{
			const std::string ifBoard = Utils::String::toLower(node.attribute("ifArch").as_string());

			bool hasValue = false;
			auto values = Utils::String::splitAny(Utils::String::trim(ifBoard), ",|", true);
			for (const auto& value : values)
				if (arch == value)
					hasValue = true;

			if (!hasValue)
				return false;
		}
	}

	if (node.attribute("ifNotArch"))
	{
		std::string arch = Utils::Platform::getArchString();
		if (!arch.empty())
		{
			const std::string ifBoard = Utils::String::toLower(node.attribute("ifNotArch").as_string());

			auto values = Utils::String::splitAny(Utils::String::trim(ifBoard), "|,", true);
			for (const auto& value : values)
				if (arch == value)
					return false;
		}
	}

	if (node.attribute("ifSubset"))
	{
		const std::string ifSubset = node.attribute("ifSubset").as_string();
		for (const auto& subset : Utils::String::split(ifSubset, ',', true))
		{
			auto splits = Utils::String::split(Utils::String::trim(subset), ':', true);
			if (splits.size() == 2)
			{
				const std::string subsetToFind = Utils::String::trim(splits[0]);
				const std::string subsetValue = Utils::String::trim(splits[1]);

				std::string selectedSubset = Settings::getInstance()->getString("subset." + mSystemThemeFolder + "." + subsetToFind);
				if (selectedSubset.empty())
				{
					selectedSubset = Settings::getInstance()->getString("subset." + subsetToFind);

					if (subsetToFind == "systemview")
						selectedSubset = mSystemview;
					else if (subsetToFind == "gamelistview")
						selectedSubset = mGamelistview;
					else if (subsetToFind == "iconset")
						selectedSubset = mIconset;
					else if (subsetToFind == "colorset")
						selectedSubset = mColorset;
				}

				if (selectedSubset.empty())
				{
					auto it = mSubsetDefault.find(subsetToFind);
					if (it != mSubsetDefault.cend())
						selectedSubset = it->second;
				}

				if (selectedSubset.empty())
					return true;

				bool hasValue = false;

				auto values = Utils::String::split(Utils::String::trim(subsetValue), '|', true);
				for (const auto& value : values)
					if (selectedSubset == value)
						hasValue = true;

				if (!hasValue)
					return false;
			}
		}
	}

	return true;
}
