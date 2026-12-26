// Per-type key extraction.
//
// getIndexableKey() normalizes metadata into the strings stored in the filter
// indexes. Some filters expose a secondary key (developer/publisher, genre
// families) that is only consulted when the primary key does not match.
#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "views/UIModeController.h"
#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#include <pugixml/src/pugixml.hpp>

#include "SystemData.h"
#include "FileData.h"
#include "CollectionSystemManager.h"
#include "Genres.h"
#include "SystemConf.h"
#include "FileTag.h"

#define UNKNOWN_LABEL "UNKNOWN"
#define INCLUDE_UNKNOWN false;

std::string FileFilterIndex::getIndexableKey(FileData* game, FilterIndexType type, bool getSecondary)
{
	std::string key;
	switch (type)
	{
	case LANG_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Language);
		break;
	}

	case REGION_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Region);
		break;
	}

	case FAMILY_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Family);
		break;
	}

	case TAG_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Tags);
		break;
	}

	case GENRE_FILTER:
	{
		key = game->getMetadata(MetaDataId::Genre);
		if (!key.empty())
		{
			auto idx = key.find('/');

			if (!getSecondary && idx != std::string::npos)
				key = Utils::String::trim(key.substr(0, idx));
			else if (getSecondary && idx == std::string::npos)
				key = "";
		}
		break;
	}

	case PLAYER_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Players);
		break;
	}

	case PUBDEV_FILTER:
	{
		key = game->getMetadata(MetaDataId::Publisher);

		if ((getSecondary && !key.empty()) || (!getSecondary && key.empty()))
			key = game->getMetadata(MetaDataId::Developer);

		break;
	}

	case RATINGS_FILTER:
	{
		int ratingNumber = 0;
		if (getSecondary)
			return UNKNOWN_LABEL;

		std::string ratingString = game->getMetadata(MetaDataId::Rating);
		if (ratingString.empty())
			return UNKNOWN_LABEL;

		float rating = Utils::String::toFloat(ratingString);
		if (rating <= 0.0f)
			return UNKNOWN_LABEL;

		if (rating > 1.0f)
			rating = 1.0f;

		ratingNumber = (int)Math::round(rating * 5);
		return std::to_string(ratingNumber) + (ratingNumber == 1 ? " STAR" : " STARS");
	}

	case FAVORITES_FILTER:
	{
		if (game->getType() != GAME)
			return "FALSE";

		key = game->getMetadata(MetaDataId::Favorite);
		break;
	}

	case KIDGAME_FILTER:
	{
		if (game->getType() != GAME)
			return "FALSE";

		key = game->getMetadata(MetaDataId::KidGame);
		break;
	}

	case PLAYED_FILTER:
		return Utils::String::toInteger(game->getMetadata(MetaDataId::PlayCount)) == 0 ? "FALSE" : "TRUE";

	case YEAR_FILTER:
	{
		key = game->getMetadata(MetaDataId::ReleaseDate);
		key = (key.length() >= 4 && key[0] >= '1' && key[0] <= '2') ? key.substr(0, 4) : "";
		break;
	}

	case CHEEVOS_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->hasCheevos() ? "TRUE" : "FALSE";
	}
		/*
		    case HASMEDIA_FILTER:
		    {
		        if (getSecondary)
		            break;

		        if (game->getType() != GAME)
		            return "FALSE";

		        return game->hasAnyMedia() ? "TRUE" : "FALSE";
		    }*/

	case ROMM_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "TRUE";

		return game->isRemote() ? "FALSE" : "TRUE";
	}

	case LIGHTGUN_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isLightGunGame() ? "TRUE" : "FALSE";
	}

	case WHEEL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isWheelGame() ? "TRUE" : "FALSE";
	}

	case TRACKBALL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isTrackballGame() ? "TRUE" : "FALSE";
	}

	case SPINNER_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isSpinnerGame() ? "TRUE" : "FALSE";
	}

	case VERTICAL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isVerticalArcadeGame() ? "TRUE" : "FALSE";
	}
	default:
		break;
	}

	if (key.empty() || (type == RATINGS_FILTER && key == "0 STARS"))
		return UNKNOWN_LABEL;

	return Utils::String::toUpper(key);
}
