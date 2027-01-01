#pragma once
#ifndef ES_RUST_LAUNCHER_COMMAND_H
#define ES_RUST_LAUNCHER_COMMAND_H

// The command of an emulator as one POSIX shell line (es-launch/src/command.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsLauncherVariable
	{
		EsText name;
		EsText value;
	};

	struct EsLauncherCommand
	{
		EsTexts arguments;   // the program, then its arguments
		const EsTexts* before;   // commands to run first, each with its arguments
		size_t beforeCount;
		const EsLauncherVariable* environment;
		size_t environmentCount;
		EsText folder;   // empty: the folder of ES
	};

	void es_launcher_shell_quote(EsText word, void* out, EsAppend append);
	void es_launcher_shell_line(const EsLauncherCommand* command, void* out, EsAppend append);
}

#endif   // ES_RUST_LAUNCHER_COMMAND_H
