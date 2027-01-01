#pragma once
#ifndef ES_APP_GUIS_ONLINE_TEXTS_H
#define ES_APP_GUIS_ONLINE_TEXTS_H

// The texts of the pages of ES-ONLINE that take gettext templates or plurals.

#include "es_rust_ui_texts.h"
#include "guis/SettingsRow.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"

#include <string>

namespace OnlineTexts
{
	inline std::string opponentPing(int ping)
	{
		const std::string connection = settingsRowText(es_online_opponent_connection(ping));
		std::string text;
		es_online_opponent_ping_message(ping, Utils::RustText::view(connection), &text, Utils::RustText::append);
		return text;
	}

	inline std::string opponentSeconds(int seconds)
	{
		std::string text;
		es_online_opponent_seconds_message(seconds, &UiTexts::host(), &text, Utils::RustText::append);
		return text;
	}
}   // namespace OnlineTexts

#endif   // ES_APP_GUIS_ONLINE_TEXTS_H
