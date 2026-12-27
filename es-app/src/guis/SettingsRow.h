#pragma once
#ifndef ES_APP_GUIS_SETTINGS_ROW_H
#define ES_APP_GUIS_SETTINGS_ROW_H

#include "guis/SettingsRowValue.h"

// What the pages of the settings ask about the rows that rust/es-utils/src/settings_page.rs describes

// Where the value of the row is
SettingsRowValue settingsRowValue(const EsSettingsRow& row);

// Some texts are the same in all the languages: "100%", the name of a driver...
std::string settingsRowText(const EsRowLabel& label);

// Whether a row can be shown. "context" is the one of the page, that Rust gives to all the functions it calls: not used
bool hasSettingsNeed(void* context, EsSettingsNeed need);

// What the program does at once when the value of a row has changed
void followSettingsChange(EsRowAfter after);

#endif   // ES_APP_GUIS_SETTINGS_ROW_H
