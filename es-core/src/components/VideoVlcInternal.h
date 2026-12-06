#pragma once

#include "components/VideoVlcComponent.h"

#include <vlc/vlc.h>

#define MATHPI 3.141592653589793238462643383279502884L

// VLC callbacks shared by VideoVlcComponent implementation files.
void* videoVlcLock(void* data, void** p_pixels);
void videoVlcUnlock(void* data, void* id, void* const* p_pixels);
void videoVlcDisplay(void* data, void* id);
void videoVlcReleaseAsync(VideoContext* ctx, libvlc_media_player_t* player);
