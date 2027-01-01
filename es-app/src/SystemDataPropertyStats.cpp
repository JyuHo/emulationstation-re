// The callbacks of the game counts, the play time and the last played date.
#include "SystemData.h"
#include "es_rust_system_data_properties.h"

#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <ctime>

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}
}   // namespace

namespace SystemDataProperties
{
	// The counts of the system, counted on first use by SystemData.
	void* systemPropertyGameCountInfo(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr ? data->getGameCountInfo() : nullptr;
	}

	int32_t systemPropertyCountInfoNumber(void*, void* info, uint8_t field)
	{
		GameCountInfo* count = static_cast<GameCountInfo*>(info);
		if (count == nullptr)
			return 0;

		switch (field)
		{
		case ES_SYSTEM_COUNT_VISIBLE_GAMES:
			return count->visibleGames;
		case ES_SYSTEM_COUNT_TOTAL_GAMES:
			return count->totalGames;
		case ES_SYSTEM_COUNT_PLAY_COUNT:
			return count->playCount;
		case ES_SYSTEM_COUNT_FAVORITE_COUNT:
			return count->favoriteCount;
		case ES_SYSTEM_COUNT_HIDDEN_COUNT:
			return count->hiddenCount;
		case ES_SYSTEM_COUNT_GAMES_PLAYED:
			return count->gamesPlayed;
		default:
			return 0;
		}
	}

	int64_t systemPropertyCountInfoPlayTime(void*, void* info)
	{
		GameCountInfo* count = static_cast<GameCountInfo*>(info);
		return count != nullptr ? static_cast<int64_t>(count->playTime) : 0;
	}

	void systemPropertyCountInfoText(void*, void* info, uint8_t field, void* out, EsAppend append)
	{
		GameCountInfo* count = static_cast<GameCountInfo*>(info);
		if (count == nullptr)
			return;

		switch (field)
		{
		case ES_SYSTEM_COUNT_MOST_PLAYED:
			appendText(count->mostPlayed, out, append);
			break;
		case ES_SYSTEM_COUNT_LAST_PLAYED_DATE:
			appendText(count->lastPlayedDate, out, append);
			break;
		default:
			break;
		}
	}

	// A date written by gamelist.xml, as Utils::Time::DateTime reads it.
	int64_t systemPropertyToTime(void*, EsText text)
	{
		return static_cast<int64_t>(Utils::Time::DateTime(Utils::RustText::text(text)).getTime());
	}

	// The date in the short format of the locale, as strftime("%x") writes it.
	void systemPropertyFormatLocalDate(void*, int64_t time, void* out, EsAppend append)
	{
		time_t clockNow = static_cast<time_t>(time);
		const struct tm* clockTstruct = localtime(&clockNow);
		if (clockTstruct == nullptr)
			return;

		char clockBuf[256];
		const size_t length = strftime(clockBuf, sizeof(clockBuf), "%x", clockTstruct);
		if (length > 0)
			append(out, reinterpret_cast<const uint8_t*>(clockBuf), length);
	}
}   // namespace SystemDataProperties
