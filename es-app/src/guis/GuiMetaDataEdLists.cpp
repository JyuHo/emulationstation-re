#include "guis/GuiMetaDataEd.h"

#include "FileTag.h"
#include "Genres.h"
#include "LocaleES.h"
#include "components/OptionListComponent.h"
#include "guis/MetadataListChoices.h"

#include <memory>
#include <string>
#include <vector>

using NameList = OptionListComponent<std::string>;

// Checks the names of the value, and gives those that ES does not know: the game keeps them
static std::vector<std::string> fill(NameList& list, bool isGenres, const std::string& value)
{
	std::vector<MetadataListChoice> choices;
	if (isGenres)
		for (const auto& genre : Genres::getGameGenres())
			choices.push_back({ genre->getLocalizedName(), std::to_string(genre->id), genre->parentId > 0 });
	else
		for (const auto& tag : FileTag::Values())
			choices.push_back({ tag.displayIcon + " " + _(tag.Name.c_str()), tag.Name, false });
	return fillMetadataList(list, choices, value);
}

void GuiMetaDataEd::addList(ComponentListRow& row, const MetaDataDecl& decl, bool isGenres)
{
	const auto list = std::make_shared<NameList>(mWindow, isGenres ? _("GENRES") : _("TAGS"), true, true);
	const auto unknown = std::make_shared<std::vector<std::string>>(fill(*list, isGenres, mMetaData->get(decl.id, false)));
	row.addElement(list, false);

	const auto value = [list, unknown]
	{
		const auto chosen = list->getSelectedObjects();
		const auto chosenViews = Utils::RustText::views(chosen);
		const auto unknownViews = Utils::RustText::views(*unknown);
		std::string names;
		es_metadata_list_value({ chosenViews.data(), chosenViews.size() }, { unknownViews.data(), unknownViews.size() }, &names, Utils::RustText::append);
		return names;
	};
	const auto show = [list, unknown, isGenres](const std::string& value)
	{ *unknown = fill(*list, isGenres, value); };
	mRows.push_back({ decl.id, value, show });
}
