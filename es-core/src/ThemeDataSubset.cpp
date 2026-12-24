#include "ThemeData.h"

#include "ThemeTree.h"

#include <algorithm>
#include <utility>

bool ThemeData::hasView(const std::string& view) const
{
	return getView(view) != nullptr;
}

ThemeData::ThemeView* ThemeData::getView(const std::string& view) const
{
	std::lock_guard<std::mutex> lock(mViewsMutex);

	auto it = mViews.find(view);
	if (it != mViews.cend())
		return &it->second;

	ThemeView made;
	if (!ThemeTree::readView(mTheme.get(), view, made))
		return nullptr;

	return &mViews.emplace(view, std::move(made)).first->second;
}

std::vector<std::pair<std::string, std::string>> ThemeData::getViewsOfTheme()
{
	std::vector<std::pair<std::string, std::string>> ret;
	for (auto& [name, displayName] : ThemeTree::readViewNames(mTheme.get()))
		if (name != "menu" && name != "system" && name != "screen" && name != "splash")
			ret.emplace_back(name, displayName.empty() ? name : displayName);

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
