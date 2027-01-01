#include "versus/VersusGames.h"

#include "es_rust.h"
#include "es_rust_versus_app.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"
#include "versus/VersusGamesFiles.h"

std::vector<std::shared_ptr<const Versus>> VersusGames::load()
{
	auto list = readVersusDefinitions(ResourceManager::getInstance()->getResourcePath(":/versus"));
	if (list.size() <= 1)
		return list;

	std::vector<const EsVersus*> items;
	items.reserve(list.size());
	for (const auto& versus : list)
		items.push_back(versus->get());
	std::vector<size_t> order(items.size());
	if (!es_versus_sort_by_name(items.data(), items.size(), order.data()))
		return list;

	std::vector<std::shared_ptr<const Versus>> sorted;
	sorted.reserve(list.size());
	for (const size_t index : order)
		sorted.push_back(std::move(list[index]));
	return sorted;
}
