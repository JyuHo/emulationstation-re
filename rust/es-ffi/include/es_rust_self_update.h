#pragma once
#ifndef ES_RUST_SELF_UPDATE_H
#define ES_RUST_SELF_UPDATE_H

// The rules of the updates of ES (es-utils/src/self_update.rs and downloads.rs). The commands that existed
// before are still declared in es_rust.h.

#include "es_rust_text.h"

extern "C"
{
	// Empty, or holding what could leave an address or a file name
	bool es_self_update_is_safe_part(EsText text);
	// "beta" for that channel, "stable" for every other value
	void es_self_update_channel(EsText choice, void* out, EsAppend append);
	// The address of the file of a release package: latest for stable, the tag for beta
	void es_self_update_package_url(EsText releases, EsText channel, EsText tag, EsText file, void* out, EsAppend append);
	// "windows-x86_64" when the Windows installer is there, else "not-packaged"
	void es_self_update_windows_platform(bool hasUninstaller, void* out, EsAppend append);
	bool es_self_update_windows_can_install(EsText platform);
	// The shell command that looks for a program in $PATH
	void es_self_update_in_path_command(EsText program, void* out, EsAppend append);
	// The exit code of a wait status, or -1 when the process did not exit normally
	int32_t es_self_update_exit_code(int32_t status);
}

#endif   // ES_RUST_SELF_UPDATE_H
