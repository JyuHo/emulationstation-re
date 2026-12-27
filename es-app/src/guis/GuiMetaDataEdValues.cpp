// What the rows of the page are worth, and what a scraper changes in them.
#include "guis/GuiMetaDataEd.h"

#include "FileTag.h"
#include "Genres.h"
#include "components/OptionListComponent.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <algorithm>
#include <cmath>
#include <set>

using ListEditor = OptionListComponent<std::string>;

static bool isList(const std::string& key)
{
	return key == "genres" || key == "tags";
}

// The names of a list that ES does not know: they were written by something else
static bool isUnknown(const std::string& key, const std::string& name)
{
	if (key == "genres")
		return Genres::getGameGenre(name) == nullptr;

	const auto tags = FileTag::Values();
	return std::none_of(tags.cbegin(), tags.cend(), [&name](const FileTag& tag)
	    { return tag.Name == name; });
}

std::string GuiMetaDataEd::valueOf(const std::shared_ptr<GuiComponent>& editor) const
{
	const std::string key = editor->getTag();
	if (key == "core" || key == "emulator")
		return std::static_pointer_cast<ListEditor>(editor)->getSelected();

	if (isList(key))
	{
		auto names = std::static_pointer_cast<ListEditor>(editor)->getSelectedObjects();
		for (const auto& name : Utils::String::split(mMetaData->get(key, false), ',', true))
			if (isUnknown(key, name))
				names.push_back(name);
		return Utils::String::join(names, ",");
	}

	// A game without a date is shown with the first day of 1970
	const std::string value = editor->getValue();
	if (mMetaData->getType(key) == MD_DATE && Utils::Time::DateTime(value).getTime() == 0)
		return "not-a-date-time";

	return value;
}

// The same value can be written in another way
bool GuiMetaDataEd::isChanged(const std::string& key, const std::string& value) const
{
	const std::string stored = mMetaData->get(key, false);
	if (isList(key))
	{
		const auto before = Utils::String::split(stored, ',', true);
		const auto after = Utils::String::split(value, ',', true);
		return std::set<std::string>(before.cbegin(), before.cend()) != std::set<std::string>(after.cbegin(), after.cend());
	}

	switch (mMetaData->getType(key))
	{
	case MD_RATING:
		return std::abs(Utils::String::toDouble(stored) - Utils::String::toDouble(value)) >= 0.000001;
	case MD_DATE:
		return Utils::Time::DateTime(stored).getTime() != Utils::Time::DateTime(value).getTime();
	default:
		return stored != value;
	}
}

void GuiMetaDataEd::addScrapedGenres(const std::string& ids)
{
	const auto selected = Utils::String::split(ids, ',', true);
	for (const auto& editor : mEditors)
	{
		if (editor->getTag() != "genres" || selected.empty())
			continue;

		const auto genres = std::static_pointer_cast<ListEditor>(editor);
		genres->clear();
		for (const auto& genre : Genres::getGameGenres())
		{
			const std::string id = std::to_string(genre->id);
			const bool isSelected = std::find(selected.cbegin(), selected.cend(), id) != selected.cend();
			genres->add(genre->getLocalizedName(), id, isSelected, false, genre->parentId > 0);
		}
	}
}
