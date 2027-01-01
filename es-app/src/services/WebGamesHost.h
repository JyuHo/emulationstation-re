#pragma once
#ifndef ES_APP_SERVICES_WEB_GAMES_HOST_H
#define ES_APP_SERVICES_WEB_GAMES_HOST_H

// The bridge between the web server pages and the rules of Rust (web_games.rs).

#include "es_rust_web_games.h"

#include <string>
#include <vector>

class FileData;
class SystemData;

EsWebGameTreeHost webGameTreeHost();
FileData* webFindGameByPath(const std::string& path);
std::vector<SystemData*> webCollectionsWithPath(const std::string& path);

#endif   // ES_APP_SERVICES_WEB_GAMES_HOST_H
