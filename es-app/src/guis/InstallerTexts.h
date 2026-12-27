#pragma once
#ifndef ES_APP_GUIS_INSTALLER_TEXTS_H
#define ES_APP_GUIS_INSTALLER_TEXTS_H

#include "LocaleES.h"
#include "es_rust_installer.h"
#include "utils/RustText.h"

#include <string>

// EsSay for a std::string: puts the pieces end to end, translated if needed
inline void sayInstallerText(void* text, EsRowLabel piece)
{
	const std::string words = Utils::RustText::text(piece.text);
	static_cast<std::string*>(text)->append(piece.isTranslated ? _(words.c_str()) : words);
}

#endif   // ES_APP_GUIS_INSTALLER_TEXTS_H
