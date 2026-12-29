#pragma once
#ifndef ES_APP_GUIS_ROMM_PAGE_TEXT_H
#define ES_APP_GUIS_ROMM_PAGE_TEXT_H

#include "es_rust_settings_page.h"

// EsRommSay for a std::string: puts the pieces end to end, translated if needed
void appendRommText(void* out, EsRowLabel piece);

#endif
