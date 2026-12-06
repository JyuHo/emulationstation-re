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

std::vector<std::pair<std::string, std::string>> ThemeData::getViewsOfTheme()
{
	std::vector<std::pair<std::string, std::string>> ret;
	for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
	{
		if (it->first == "menu" || it->first == "system" || it->first == "screen" || it->first == "splash")
			continue;

		ret.emplace_back(it->first, it->second.displayName.empty() ? it->first : it->second.displayName);
	}

	return ret;
}

// Resolves subset names and default values for the current view.
std::vector<Subset> ThemeData::getSubSet(const std::vector<Subset>& subsets, const std::string& subset)
{
	std::vector<Subset> ret;

	for (const auto& it : subsets)
		if (it.subset == subset)
			ret.push_back(it);

	return ret;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): theme parsing keeps legacy exception/static patterns
std::vector<std::string> ThemeData::getSubSetNames(const std::string ofView)
{
	std::vector<std::string> ret;

	for (const auto& it : mSubsets)
	{
		if (std::find(ret.cbegin(), ret.cend(), it.subset) == ret.cend())
		{
			if (ofView.empty())
				ret.push_back(it.subset);
			else
			{
				if (std::find(it.appliesTo.cbegin(), it.appliesTo.cend(), ofView) != it.appliesTo.cend())
					ret.push_back(it.subset);
				/*	else
				    {
				        auto viewIt = mViews.find(ofView);
				        if (viewIt != mViews.cend())
				        {
				            for (const auto& applyTo : it.appliesTo)
				            {
				                if (viewIt->second.isOfType(applyTo))
				                {
				                    ret.push_back(it.subset);
				                    break;
				                }
				            }
				        }
				    }*/
			}
		}
	}

	return ret;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): theme parsing keeps legacy exception/static patterns
std::string ThemeData::getDefaultSubSetValue(const std::string subsetname)
{
	for (const auto& it : mSubsets)
		if (it.subset == subsetname)
			return it.name;

	return "";
}
