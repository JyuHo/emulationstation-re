// The filters start again: for other games, or for another search.
#include "FileFilterIndex.h"

#include "FileTag.h"
#include "Settings.h"
#include "es_rust.h"
#include "es_rust_app_custom_filters.h"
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
	const EsFilterUiModeHost host = {
		nullptr,
		[](void*) noexcept
		{ return Settings::getInstance()->getBool("ForceDisableFilters"); },
		[](void*) noexcept
		{ return UIModeController::getInstance()->isUIModeKid(); },
	};
	es_filters_apply_ui_mode(mFilters.get(), &host);
}
