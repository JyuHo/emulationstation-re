#include "views/gamelist/GameBadges.h"

#include "components/ImageComponent.h"
#include "views/gamelist/GameFacts.h"

#include <map>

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
	std::map<EsGameFact, EsGameAnswer> answers;   // most themes have few badges: only those are asked for
	for (const GameBadge& badge : badges)
	{
		if (badge.component == nullptr)
			continue;

		const EsGameFact fact = badge.kind.fact;
		if (!answers.contains(fact))
			answers[fact] = GameFacts::ask(game, fact);
		badge.component->setVisible(es_game_badge_is_visible(badge.kind.when, answers[fact]));
	}
}
