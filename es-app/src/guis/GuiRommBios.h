#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_BIOS_H
#define ES_APP_GUIS_GUI_ROMM_BIOS_H

#include <functional>

class FileData;
class Window;

// RomM firmware: the launch check (missing BIOS files downloaded before ES checks them) and the
// settings actions that fill the ES-RE BIOS folder.
class GuiRommBios
{
  public:
	static void checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady);
	static void downloadAll(Window* window);
	static void downloadMissing(Window* window);
};

#endif   // ES_APP_GUIS_GUI_ROMM_BIOS_H
