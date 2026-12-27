#include "guis/GuiMetaDataEd.h"

#include "FileTag.h"
#include "Genres.h"
#include "LocaleES.h"
#include "components/OptionListComponent.h"
#include "utils/StringUtil.h"

#include <memory>
#include <string>
#include <vector>

using NameList = OptionListComponent<std::string>;

// Checks the names of the value, and gives those that ES does not know: the game keeps them
static std::vector<std::string> fill(NameList& list, bool isGenres, const std::string& value)
{
	std::vector<std::string> left = Utils::String::split(value, ',', true);
	const auto add = [&list, &left](const std::string& name, const std::string& id, bool isChild)
	{ list.add(name, id, std::erase(left, id) > 0, false, isChild); };

	list.clear();
	if (isGenres)
		for (const auto& genre : Genres::getGameGenres())
			add(genre->getLocalizedName(), std::to_string(genre->id), genre->parentId > 0);
	else
		for (const auto& tag : FileTag::Values())
			add(tag.displayIcon + " " + _(tag.Name.c_str()), tag.Name, false);
	return left;
}

void GuiMetaDataEd::addList(ComponentListRow& row, const MetaDataDecl& decl, bool isGenres)
{
	const auto list = std::make_shared<NameList>(mWindow, isGenres ? _("GENRES") : _("TAGS"), true, true);
	const auto unknown = std::make_shared<std::vector<std::string>>(fill(*list, isGenres, mMetaData->get(decl.id, false)));
	row.addElement(list, false);

	const auto value = [list, unknown]
	{
		std::vector<std::string> names = list->getSelectedObjects();
		names.insert(names.end(), unknown->cbegin(), unknown->cend());
		return Utils::String::join(names, ",");
	};
	const auto show = [list, unknown, isGenres](const std::string& value)
	{ *unknown = fill(*list, isGenres, value); };
	mRows.push_back({ decl.id, value, show });
}
