#pragma once
#ifndef ES_RUST_SYSTEM_SETTINGS_H
#define ES_RUST_SYSTEM_SETTINGS_H

// The settings and rules of the systems (es-utils/src/system_settings.rs and system_view_settings.rs).
// C++ reads and writes the settings; Rust chooses their keys, the fallbacks and the view mode update.

#include "es_rust_text.h"

extern "C"
{
	void es_system_setting_key(EsText system, EsText setting, void* out, EsAppend append);   // <system>.<setting>
	// The key of ShowFilenames: the one of the parent group when there is one, else the one of the system
	void es_system_show_filenames_key(bool hasGroup, EsText group, EsText system, void* out, EsAppend append);
	bool es_system_show_favorites_first(EsText name, bool global, EsText scoped);
	bool es_system_is_game_system(EsText name);                               // false for retropie and retrobat
	int32_t es_system_index_directory_depth(int32_t global, EsText scoped);   // 0 is unlimited

	struct EsSystemViewModeChange
	{
		bool changed;
		EsText mode;          // the normalized mode to keep
		EsText defaultView;   // the value of <system>.defaultView
		EsText gridSize;      // the value of <system>.gridSize
	};
	void es_system_view_mode_change(EsText currentMode, EsText requestedMode, float currentX, float currentY,
	    float requestedX, float requestedY, EsText gridText, void* out,
	    void (*set)(void* out, const EsSystemViewModeChange* change));
}

#endif   // ES_RUST_SYSTEM_SETTINGS_H
