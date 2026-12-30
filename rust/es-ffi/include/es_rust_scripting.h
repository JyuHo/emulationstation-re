#pragma once
#ifndef ES_RUST_SCRIPTING_H
#define ES_RUST_SCRIPTING_H

// Part of es_rust.h: the commands of the scripts of the events (es-utils/src/scripting.rs).

#include "es_rust_text.h"

extern "C"
{
	// The command line of a script: quoted when it has a space, then the event and the arguments.
	void es_script_command(EsText script, EsText event, EsText arg1, EsText arg2, EsText arg3, void* out, EsAppend append);
	bool es_script_supported(EsText path);   // a script of an event, from its extension
}

#endif   // ES_RUST_SCRIPTING_H
