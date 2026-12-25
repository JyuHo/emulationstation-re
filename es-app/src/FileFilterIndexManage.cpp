// The filters start again: for other games, or for another search.
#include "FileFilterIndex.h"

#include "FileTag.h"
#include "Settings.h"
#include "es_rust.h"
#include "romm/RommCatalog.h"
#include "utils/RustText.h"
#include "views/UIModeController.h"

using Utils::RustText::view;

void FileFilterIndex::resetIndex()
{
	const auto allTags = FileTag::Values();
	std::vector<EsText> tags;
	for (const FileTag& tag : allTags)
		tags.push_back(view(tag.Name));

	// The menu hides the filters without values
	es_filters_reset(mFilters.get(), { tags.data(), tags.size() }, Romm::RommCatalog::isActive());
}

void FileFilterIndex::resetFilters()
{
	es_filters_clear(mFilters.get());
	setUIModeFilters();
}

void FileFilterIndex::setUIModeFilters()
{
	if (Settings::getInstance()->getBool("ForceDisableFilters") || !UIModeController::getInstance()->isUIModeKid())
		return;

	const std::vector<std::string> yes = { "TRUE" };
	setFilter(KIDGAME_FILTER, &yes);
}
