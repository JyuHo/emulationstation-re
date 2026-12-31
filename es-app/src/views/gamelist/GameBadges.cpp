#include "views/gamelist/GameBadges.h"

#include "components/ImageComponent.h"
#include "es_rust_ui_finish.h"
#include "views/gamelist/GameFacts.h"

std::vector<GameBadge> GameBadge::all()
{
	std::vector<GameBadge> badges;
	GameBadge badge = {};
	while (es_game_badge(badges.size(), &badge.kind))
		badges.push_back(badge);
	return badges;
}

void GameBadges::update(const std::vector<GameBadge>& badges, FileData* game)
{
	es_game_badges_update(reinterpret_cast<const EsGameBadgeData*>(badges.data()), badges.size(), game, [](void* context, EsGameFact fact)
	    { return GameFacts::ask(static_cast<FileData*>(context), fact); }, &badges, [](const void* context, size_t index, bool visible)
	    { static_cast<const std::vector<GameBadge>*>(context)->at(index).component->setVisible(visible); });
}
