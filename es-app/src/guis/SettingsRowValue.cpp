// Reads and writes the values of the settings. The ones of the system can be in es_settings.cfg too: SystemConf knows.
#include "guis/SettingsRowValue.h"

#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_ui_final_guards.h"
#include "utils/StringUtil.h"

bool SettingsRowValue::isOn() const
{
	if (store == EsRowStore::SystemBool)
		return SystemConf::getInstance()->getBool(key);
	return es_settings_row_bool(Settings::getInstance()->getBool(key), store == EsRowStore::NotBool);
}

bool SettingsRowValue::turn(bool isOn) const
{
	if (store == EsRowStore::SystemBool)
		return SystemConf::getInstance()->setBool(key, isOn);
	return Settings::getInstance()->setBool(key, es_settings_row_bool(isOn, store == EsRowStore::NotBool));
}

// A number of a list is given as a text, as its choices are
std::string SettingsRowValue::text() const
{
	if (store == EsRowStore::System)
		return SystemConf::getInstance()->get(key);
	if (store == EsRowStore::Int)
		return std::to_string(Settings::getInstance()->getInt(key));
	return Settings::getInstance()->getString(key);
}

bool SettingsRowValue::write(const std::string& text) const
{
	if (store == EsRowStore::System)
		return SystemConf::getInstance()->set(key, text);
	if (store == EsRowStore::Int)
		return Settings::getInstance()->setInt(key, Utils::String::toInteger(text));
	return Settings::getInstance()->setString(key, text);
}

// The numbers of a slider: es_settings.cfg keeps most of them as whole numbers
float SettingsRowValue::number() const
{
	if (store == EsRowStore::Float)
		return Settings::getInstance()->getFloat(key);
	return es_settings_row_number(Settings::getInstance()->getInt(key), scale);
}

bool SettingsRowValue::setNumber(float number) const
{
	if (store == EsRowStore::Float)
		return Settings::getInstance()->setFloat(key, number);
	return Settings::getInstance()->setInt(key, es_settings_row_set_number(number, scale));
}
