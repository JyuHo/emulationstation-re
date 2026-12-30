#pragma once
#ifndef ES_APP_SCREEN_SAVER_HOST_INTERNAL_H
#define ES_APP_SCREEN_SAVER_HOST_INTERNAL_H

// Each part of ScreenSaverHost.cpp fills the callbacks it owns in the host.
#include "es_rust_text.h"

#include <cstdint>
#include <string>

struct EsSaverHost;

// Gives a text to Rust, which copies it during the call.
inline void screenSaverHostGive(const std::string& value, void* out, EsAppend append) noexcept
{
	if (!value.empty())
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
}

void screenSaverHostFillFiles(EsSaverHost& host);
void screenSaverHostFillGames(EsSaverHost& host);
void screenSaverHostFillActions(EsSaverHost& host);

#endif   // ES_APP_SCREEN_SAVER_HOST_INTERNAL_H
