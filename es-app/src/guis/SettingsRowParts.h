#pragma once
#ifndef ES_APP_GUIS_SETTINGS_ROW_PARTS_H
#define ES_APP_GUIS_SETTINGS_ROW_PARTS_H

#include "es_rust_settings_page.h"

// Parts of the functions of SettingsRow.h

// Whether a row can be shown, for the ones that ask for a script of the system
bool hasSettingsScript(EsSettingsNeedKind kind);

// What follows a change of the settings of the sound
void followSoundChange(EsRowAfter after);

#endif   // ES_APP_GUIS_SETTINGS_ROW_PARTS_H
