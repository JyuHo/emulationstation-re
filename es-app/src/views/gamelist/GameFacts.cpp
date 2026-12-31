// What the badges of the themes tell about a game.

#include "views/gamelist/GameFacts.h"

#include "FileData.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "views/gamelist/GameFactsHost.h"

namespace
{
	EsGameAnswer answer(bool isTrue)
	{
		return isTrue ? EsGameAnswer::Yes : EsGameAnswer::No;
	}

	// With the preloaded medias, those that do not exist are already forgotten
	bool hasFile(FileData* game, MetaDataId id)
	{
		return GameFactsHost::hasMedia(game, id);
	}

	EsGameAnswer saveStates(FileData* game)
	{
		return GameFactsHost::saveStatesAnswer(game);
	}

	bool hasSeveralSystems(FileData* game)
	{
		return es_game_has_several_systems(game->getSystem()->isCollection(), game->getSystem()->isGameSystem());
	}

	EsGameAnswer achievements(FileData* game)
	{
		return es_game_service(SystemConf::getInstance()->getBool("global.retroachievements"), game->getSourceFileData()->getSystem()->isCheevosSupported(), hasSeveralSystems(game), game->hasCheevos());
	}

	EsGameAnswer netplay(FileData* game)
	{
		return es_game_service(SystemConf::getInstance()->getBool("global.netplay"), game->getSourceFileData()->getSystem()->isNetplaySupported(), hasSeveralSystems(game), game->isNetplaySupported());
	}
}   // namespace

EsGameAnswer GameFacts::ask(FileData* game, EsGameFact fact)
{
	switch (fact)
	{
	case EsGameFact::KidGame:
		return answer(game->getKidGame());
	case EsGameFact::GunGame:
		return answer(game->isLightGunGame());
	case EsGameFact::WheelGame:
		return answer(game->isWheelGame());
	case EsGameFact::TrackballGame:
		return answer(game->isTrackballGame());
	case EsGameFact::SpinnerGame:
		return answer(game->isSpinnerGame());
	case EsGameFact::Achievements:
		return achievements(game);
	case EsGameFact::Netplay:
		return netplay(game);
	case EsGameFact::Favorite:
		return answer(game->getFavorite());
	case EsGameFact::Hidden:
		return answer(game->getHidden());
	case EsGameFact::Manual:
		return answer(hasFile(game, MetaDataId::Manual) || hasFile(game, MetaDataId::Magazine));
	case EsGameFact::Map:
		return answer(hasFile(game, MetaDataId::Map));
	case EsGameFact::SaveStates:
		return saveStates(game);
	}
	return EsGameAnswer::None;
}
