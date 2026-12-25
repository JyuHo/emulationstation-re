// The games that the filters show: Rust decides, and asks here what only FileData knows.
#include "FileFilterIndex.h"

#include "FileData.h"
#include "Genres.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include <algorithm>
#include <utility>

using Utils::RustText::view;

namespace
{
	bool isChinese()
	{
		const std::string language = SystemConf::getInstance()->get("system.language");
		return language == "zh_CN" || language == "zh_TW";
	}
}   // namespace

int FileFilterIndex::showFile(FileData* game) const
{
	if (game == nullptr)
		return 0;

	FileData* source = game->getSourceFileData();
	const std::string system = source->getSystem() != nullptr ? source->getSystem()->getName() : "";

	if (game->getType() == FOLDER && isFiltered())
	{
		const auto& children = static_cast<FolderData*>(game)->getChildren();
		const auto isShown = [this](FileData* child)
		{ return showFile(child) != 0; };
		return es_filters_has_system(mFilters.get(), view(system)) && std::ranges::any_of(children, isShown) ? 1 : 0;
	}

	const std::string name = source->getName();
	const EsFilteredGame filtered{ std::as_const(*game).getMetadata().fields(), view(name), view(system), game->getType() == GAME, game, hasTrait, hasMedia };
	return es_filters_score(mFilters.get(), &filtered, Genres::names(), isChinese());
}
