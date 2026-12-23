#pragma once
#ifndef ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H
#define ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H

#include "HttpReq.h"

// The HTTP options of the requests of the RetroAchievements files: the user agent comes from the API key.
HttpReqOptions getHttpOptions();

#endif   // ES_APP_RETRO_ACHIEVEMENTS_INTERNAL_H
