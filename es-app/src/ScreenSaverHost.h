#pragma once
#ifndef ES_APP_SCREEN_SAVER_HOST_H
#define ES_APP_SCREEN_SAVER_HOST_H

// The host callbacks that the Rust screensaver logic uses (es-utils/src/screensaver).
struct EsSaverHost;

const EsSaverHost* screenSaverHost();

#endif   // ES_APP_SCREEN_SAVER_HOST_H
