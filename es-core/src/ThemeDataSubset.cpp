#include "ThemeData.h"

#include "ThemeTree.h"
#include "es_rust_theme_subset.h"
#include "utils/RustText.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace
{
	struct SubsetViews
	{
		std::vector<EsText> appliesTo;
		std::vector<EsThemeSubsetInput> items;

		explicit SubsetViews(const std::vector<Subset>& subsets)
		{
			size_t total = 0;
			for (const auto& subset : subsets)
				total += subset.appliesTo.size();

			appliesTo.reserve(total);
			items.reserve(subsets.size());
			for (const auto& subset : subsets)
			{
				const size_t first = appliesTo.size();
				for (const auto& view : subset.appliesTo)
					appliesTo.push_back(Utils::RustText::view(view));

				const EsTexts views{ subset.appliesTo.empty() ? nullptr : appliesTo.data() + first, subset.appliesTo.size() };
				items.push_back({ Utils::RustText::view(subset.subset), Utils::RustText::view(subset.name), views });
			}
		}

		EsThemeSubsets list() const
		{
			return { items.data(), items.size() };
		}
	};
}   // namespace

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
	const auto names = ThemeTree::readViewNames(mTheme.get());
	std::vector<EsThemeViewName> views;
	views.reserve(names.size());
	for (const auto& [name, displayName] : names)
		views.push_back({ Utils::RustText::view(name), Utils::RustText::view(displayName) });

	std::vector<std::pair<std::string, std::string>> ret;
	es_theme_views_of_theme({ views.data(), views.size() }, &ret, [](void* out, EsText name, EsText displayName)
	    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(Utils::RustText::text(name), Utils::RustText::text(displayName)); });
	return ret;
}

// Resolves subset names and default values for the current view.
std::vector<Subset> ThemeData::getSubSet(const std::vector<Subset>& subsets, const std::string& subset)
{
	const SubsetViews views(subsets);
	std::vector<size_t> places;
	es_theme_subset_matches(views.list(), Utils::RustText::view(subset), &places, [](void* out, size_t place)
	    { static_cast<std::vector<size_t>*>(out)->push_back(place); });

	std::vector<Subset> ret;
	ret.reserve(places.size());
	for (const size_t place : places)
		ret.push_back(subsets[place]);
	return ret;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): theme parsing keeps legacy exception/static patterns
std::vector<std::string> ThemeData::getSubSetNames(const std::string ofView)
{
	const SubsetViews views(mSubsets);
	std::vector<std::string> ret;
	es_theme_subset_names(views.list(), Utils::RustText::view(ofView), &ret, [](void* out, EsText name)
	    { static_cast<std::vector<std::string>*>(out)->emplace_back(Utils::RustText::text(name)); });
	return ret;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param): theme parsing keeps legacy exception/static patterns
std::string ThemeData::getDefaultSubSetValue(const std::string subsetname)
{
	const SubsetViews views(mSubsets);
	std::string ret;
	es_theme_subset_default_value(views.list(), Utils::RustText::view(subsetname), &ret, Utils::RustText::append);
	return ret;
}
