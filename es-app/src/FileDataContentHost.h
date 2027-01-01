#pragma once
#ifndef ES_APP_FILE_DATA_CONTENT_HOST_H
#define ES_APP_FILE_DATA_CONTENT_HOST_H

#include <string>

struct SystemEnvironmentData;

// Whether a game has content files named by its own file, decided by Rust.
bool fileHasContentFiles(const std::string& path, bool isSource, const SystemEnvironmentData* environment);

#endif   // ES_APP_FILE_DATA_CONTENT_HOST_H
