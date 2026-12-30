#pragma once
#ifndef ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H
#define ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H

// The timings of the screensaver live in rust/es-utils/src/screensaver/mod.rs. These values are kept
// here for the old readers of this header.
#define FADE_TIME (500)
#define DATE_TIME_UPDATE_INTERVAL (100)
#define STATIC_SCREENSAVER_POLL_INTERVAL (100)

#endif   // ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H
