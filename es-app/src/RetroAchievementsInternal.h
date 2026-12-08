#pragma once
#ifndef ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H
#define ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H

#include "HttpReq.h"

#include <rapidjson/document.h>

#include <string>

// Helpers shared by the RetroAchievements files: the HTTP options (user agent built from the API
// key) and the tolerant JSON readers, which accept a number where the API documents a string.
HttpReqOptions getHttpOptions();
int jsonInt(const rapidjson::Value& val, const std::string& name);
std::string jsonString(const rapidjson::Value& val, const std::string& name);

#endif   // ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H
