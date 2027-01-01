#pragma once
#ifndef ES_APP_VERSUS_VERSUS_APP_TEXT_H
#define ES_APP_VERSUS_VERSUS_APP_TEXT_H

// Texts of the remaining rules of the matches, now in Rust: the translated pieces go through _().

#include "LocaleES.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"

#include <string>

inline std::string versusAppText(EsVersusPiece piece)
{
	const std::string text = Utils::RustText::text(piece.text);
	return piece.isTranslated ? std::string(_(text.c_str())) : text;
}

inline void appendVersusAppText(void* out, EsVersusPiece piece)
{
	static_cast<std::string*>(out)->append(versusAppText(piece));
}

#endif   // ES_APP_VERSUS_VERSUS_APP_TEXT_H
