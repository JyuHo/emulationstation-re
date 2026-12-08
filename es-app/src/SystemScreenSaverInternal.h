#pragma once
#ifndef ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H
#define ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H

// Timings shared by the screensaver files: the fade duration, the date/time refresh and the
// polling interval used for input devices that need a poll (lightguns) when nothing is animated.
#define FADE_TIME (500)
#define DATE_TIME_UPDATE_INTERVAL (100)
#define STATIC_SCREENSAVER_POLL_INTERVAL (100)

#endif   // ES_APP_SYSTEM_SCREEN_SAVER_INTERNAL_H
