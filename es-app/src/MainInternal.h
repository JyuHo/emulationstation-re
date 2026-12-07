#pragma once
#ifndef ES_APP_MAIN_INTERNAL_H
#define ES_APP_MAIN_INTERNAL_H

#include <string>

class Window;
class SystemScreenSaver;

// Command line state of main(), shared by the argument parser and the video mode.
extern std::string gPlayVideo;
extern int gPlayVideoDuration;
extern bool gRenderDemo;
extern std::string gRenderDemoCapture;
extern bool enable_startup_game;

// Startup steps and modes, kept out of main() so that each file has one responsibility.
bool parseArgs(int argc, char* argv[]);
bool parseDisplayArgs(int argc, char* argv[]);
bool parseSystemArgs(int argc, char* argv[]);
bool verifyHomeFolderExists();
bool loadSystemConfigFile(Window* window, const char** errorString);
int setLocale(char* argv1);
void signalHandler(int signum);
void onExit();
void playVideo();
void launchStartupGame();
void runMainLoop(Window& window, SystemScreenSaver& screensaver);
void shutdownEmulationStation(Window& window, char* argv[]);

#endif   // ES_APP_MAIN_INTERNAL_H
