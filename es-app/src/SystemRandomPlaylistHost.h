#pragma once
#ifndef ES_APP_SYSTEM_RANDOM_PLAYLIST_HOST_H
#define ES_APP_SYSTEM_RANDOM_PLAYLIST_HOST_H

#include "es_rust_app_custom_filters.h"

#include <vector>

class FileData;

// The media paths of the files of a system, for the random background playlist of Rust.
EsRandomPlaylistMediaHost randomPlaylistMediaHost(const std::vector<FileData*>& files);

#endif   // ES_APP_SYSTEM_RANDOM_PLAYLIST_HOST_H
