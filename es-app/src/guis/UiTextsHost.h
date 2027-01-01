#pragma once
#ifndef ES_APP_GUIS_UI_TEXTS_HOST_H
#define ES_APP_GUIS_UI_TEXTS_HOST_H

// The gettext callbacks that the text rules of Rust ask for: `_`, `ngettext` and `pgettext`.

#include "LocaleES.h"
#include "es_rust_ui_texts.h"
#include "utils/RustText.h"

#include <cstring>
#include <string>

namespace UiTexts
{
	inline void translate(void*, EsText text, bool isTranslated, void* out, EsAppend append) noexcept
	{
		const std::string words = Utils::RustText::text(text);
		if (!isTranslated)
		{
			append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
			return;
		}
		const std::string translated = _(words.c_str());
		append(out, reinterpret_cast<const uint8_t*>(translated.data()), translated.size());
	}

	inline void plural(void*, EsUiPlural plural, int32_t count, void* out, EsAppend append) noexcept
	{
		const char* text = nullptr;
		switch (plural)
		{
		case EsUiPlural::StartsInDays:
			text = ngettext("Starts in %i day", "Starts in %i days", count);
			break;
		case EsUiPlural::DaysLeft:
			text = ngettext("%i day left", "%i days left", count);
			break;
		case EsUiPlural::PlayersWaiting:
			text = ngettext("%i player is waiting", "%i players are waiting", count);
			break;
		case EsUiPlural::SecondsToAnswer:
			text = ngettext("%i second to answer", "%i seconds to answer", count);
			break;
		case EsUiPlural::Accounts:
			text = ngettext("%i ACCOUNT OF %i", "%i ACCOUNTS OF %i", count);
			break;
		case EsUiPlural::Collections:
			text = ngettext("%i COLLECTION", "%i COLLECTIONS", count);
			break;
		case EsUiPlural::Items:
			text = ngettext("%i ITEM", "%i ITEMS", count);
			break;
		case EsUiPlural::Games:
			text = ngettext("%i GAME", "%i GAMES", count);
			break;
		case EsUiPlural::FolderGames:
			text = ngettext("This folder contains %i game, including: %s", "This folder contains %i games, including: %s", count);
			break;
		}
		if (text != nullptr)
			append(out, reinterpret_cast<const uint8_t*>(text), std::strlen(text));
	}

	inline void joystick(void*, EsText text, void* out, EsAppend append) noexcept
	{
		const std::string words = Utils::RustText::text(text);
		const std::string translated = pgettext("joystick", words.c_str());
		append(out, reinterpret_cast<const uint8_t*>(translated.data()), translated.size());
	}

	inline const EsUiTexts& host()
	{
		static const EsUiTexts callbacks = { nullptr, translate, plural, joystick };
		return callbacks;
	}
}   // namespace UiTexts

#endif   // ES_APP_GUIS_UI_TEXTS_HOST_H
