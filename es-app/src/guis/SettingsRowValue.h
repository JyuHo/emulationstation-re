#pragma once
#ifndef ES_APP_GUIS_SETTINGS_ROW_VALUE_H
#define ES_APP_GUIS_SETTINGS_ROW_VALUE_H

#include "es_rust_settings_page.h"

#include <string>

// The value of a row of a page of the settings: where it is, and its type. The functions that write return whether it has
// changed
struct SettingsRowValue
{
	EsRowStore store;
	std::string key;
	int scale;   // of a whole number of a slider

	bool isOn() const;
	bool turn(bool isOn) const;
	std::string text() const;
	bool write(const std::string& text) const;
	float number() const;
	bool setNumber(float number) const;
};

#endif   // ES_APP_GUIS_SETTINGS_ROW_VALUE_H
