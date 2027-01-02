#pragma once
#ifndef ES_RUST_SETTINGS_H
#define ES_RUST_SETTINGS_H

// The values of es_settings.cfg (es-utils/src/setting_values.rs) and of the configuration of the system (config.rs). Any thread
// can use them.

#include "es_rust_text.h"

extern "C"
{
	struct EsSettings;

	enum EsSettingKind : uint8_t
	{
		ES_SETTING_BOOL,
		ES_SETTING_INT,
		ES_SETTING_FLOAT,
		ES_SETTING_TEXT,
		ES_SETTING_NONE   // no value has this name
	};
	struct EsSetting
	{
		EsText name;
		EsText text;
		double number;   // the value, but for a text
		EsSettingKind kind;
	};
	enum EsSettingsSaved : uint8_t
	{
		ES_SETTINGS_UNCHANGED,   // nothing to write
		ES_SETTINGS_SAVED,
		ES_SETTINGS_FAILED   // the next call tries again
	};

	// With the first values. `memory`: the one of the computer, in bytes, or 0
	EsSettings* es_settings_new(uint64_t memory);
	void es_settings_share(const EsSettings* settings);   // with the rest of Rust
	void es_settings_free(EsSettings* settings);

	// Puts the values of a file over those that are there. `changed` receives the names of the ones that are new.
	// False if the file is not right: `error` receives why
	bool es_settings_load(const EsSettings* settings, EsText file, void* out, EsAppend changed, void* error, EsAppend append);
	EsSettingsSaved es_settings_save(const EsSettings* settings, EsText file);

	double es_settings_number(const EsSettings* settings, EsSettingKind kind, EsText name);   // 0 without a value
	void es_settings_text(const EsSettings* settings, EsText name, void* out, EsAppend append);
	bool es_settings_set(const EsSettings* settings, const EsSetting* setting);   // false if it had this value
	EsSettingKind es_settings_kind(const EsSettings* settings, EsText name);
	void es_settings_names(const EsSettings* settings, bool onlyTexts, void* out, EsAppend add);

	// The configuration of the system: lines key=value, that other programs use too
	struct EsConfig;

	EsConfig* es_config_open(EsText file, bool* isRead);   // without values if the file cannot be read
	void es_config_close(EsConfig* config);
	void es_config_get(const EsConfig* config, EsText key, void* out, EsAppend append);
	bool es_config_set(const EsConfig* config, EsText key, EsText value);   // false if it had this value
	void es_config_keys(const EsConfig* config, EsText start, void* out, EsAppend add);   // those of the file, in order
	EsSettingsSaved es_config_save(const EsConfig* config);   // the file must exist
}

#endif   // ES_RUST_SETTINGS_H
