#pragma once
#ifndef ES_APP_CONTROL_CENTER_INTERNAL_H
#define ES_APP_CONTROL_CENTER_INTERNAL_H

#include "ControlCenter.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

// Helpers of the control center, split by responsibility: the buttons that are held, the X11 windows and
// the screen capture used for melonDS thumbnails. The panel logic itself stays in ControlCenter.cpp
// and its show/hide/save-state files.
namespace ControlCenterDetail
{
	bool isAnyButtonHeld();   // on any pad that is open

	// Unmaps or maps the X11 window behind an SDL window, for the compositors that keep a hidden
	// Xwayland window mapped.
	void setX11Mapped(SDL_Window* window, bool mapped);

	// Window manager requests on X11 windows (0 when there is none, e.g. a Wayland game). KWin
	// refuses SDL's activation of the panel, opened from a pad event, and keeps an active
	// fullscreen game above it: the panel is activated the way a pager does it, and the game is
	// kept above the desktop panels while it is not the active window.
	unsigned long x11Window(SDL_Window* window);
	unsigned long x11ActiveWindow();
	void x11Activate(unsigned long window);
	void x11SetKeepAbove(unsigned long window, bool above);

	// Captures the screen (game in front) to path, or returns false when no tool works.
	bool captureScreen(const std::string& path);
}   // namespace ControlCenterDetail

#endif   // ES_APP_CONTROL_CENTER_INTERNAL_H
