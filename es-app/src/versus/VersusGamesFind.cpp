#include "versus/VersusGames.h"

#include "FileData.h"
#include "es_rust.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"
#include "versus/VersusGamesHost.h"
#include "versus/VersusMatch.h"

using Utils::RustText::view;

FileData* VersusGames::findGame(const Versus& versus)
{
	VersusGamesHostContext context;
	const EsVersusGamesHost host = versusGamesHost(context);
	return static_cast<FileData*>(es_versus_find_game(versus.get(), &host));
}

std::shared_ptr<const Versus> VersusGames::find(const VersusRoom& room, FileData*& game)
{
	game = nullptr;
	const auto games = load();
	if (games.empty())
		return nullptr;

	std::vector<const EsVersus*> items;
	items.reserve(games.size());
	for (const auto& versus : games)
		items.push_back(versus->get());

	VersusGamesHostContext context;
	const EsVersusGamesHost host = versusGamesHost(context);
	void* foundGame = nullptr;
	const int64_t found = es_versus_find_in_list(view(room.game), room.prints, items.data(), items.size(), &host, &foundGame);
	if (found < 0)
		return nullptr;
	game = static_cast<FileData*>(foundGame);
	return games[static_cast<size_t>(found)];
}
