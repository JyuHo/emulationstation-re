#pragma once
#ifndef ES_APP_GUIS_SETTINGS_ROW_ROMM_H
#define ES_APP_GUIS_SETTINGS_ROW_ROMM_H

#include "es_rust_settings_page.h"

// What follows a change of a value in the pages of RomM: the medias, the play time and the saves
void followRommChange(EsRowAfter after);

#endif   // ES_APP_GUIS_SETTINGS_ROW_ROMM_H
