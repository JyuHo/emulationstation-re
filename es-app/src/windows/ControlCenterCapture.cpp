// The picture of the screen, for the states that have none of their own
#include "ControlCenterInternal.h"

#include "Log.h"

#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include <windows.h>

#include <memory>
#include <type_traits>

namespace ControlCenterDetail
{
	namespace
	{
		void releaseScreen(HDC dc)
		{
			ReleaseDC(nullptr, dc);
		}

		void deleteDc(HDC dc)
		{
			DeleteDC(dc);
		}

		void deleteBitmap(HBITMAP bitmap)
		{
			DeleteObject(bitmap);
		}

		using DcPtr = std::unique_ptr<std::remove_pointer_t<HDC>, void (*)(HDC)>;
		using BitmapPtr = std::unique_ptr<std::remove_pointer_t<HBITMAP>, void (*)(HBITMAP)>;

		struct SelectedBitmap
		{
			HDC dc;
			HGDIOBJ previous;

			~SelectedBitmap()
			{
				SelectObject(dc, previous);
			}
		};

		// The manifest is per-monitor DPI aware, so the monitor coordinates are physical pixels.
		// The game is in front again when the panel has hidden itself.
		bool gameMonitor(RECT& area)
		{
			HMONITOR monitor = MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTONEAREST);
			if (monitor == nullptr)
				monitor = MonitorFromWindow(nullptr, MONITOR_DEFAULTTOPRIMARY);
			MONITORINFO info = {};
			info.cbSize = sizeof(info);
			if (monitor == nullptr || !GetMonitorInfoW(monitor, &info))
			{
				LOG(LogWarning) << "ControlCenter: cannot find the screen of the game: " << GetLastError();
				return false;
			}
			area = info.rcMonitor;
			return true;
		}

		bool captureDesktop(const RECT& area, void*& pixels, BitmapPtr& bitmap)
		{
			const int width = area.right - area.left;
			const int height = area.bottom - area.top;
			if (width <= 0 || height <= 0)
			{
				LOG(LogWarning) << "ControlCenter: invalid screen capture size";
				return false;
			}
			DcPtr screen(GetDC(nullptr), releaseScreen);
			if (screen == nullptr)
			{
				LOG(LogWarning) << "ControlCenter: cannot get the screen device context: " << GetLastError();
				return false;
			}
			DcPtr memory(CreateCompatibleDC(screen.get()), deleteDc);
			if (memory == nullptr)
			{
				LOG(LogWarning) << "ControlCenter: cannot create the capture device context: " << GetLastError();
				return false;
			}
			BITMAPINFO info = {};
			info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			info.bmiHeader.biWidth = width;
			info.bmiHeader.biHeight = -height;
			info.bmiHeader.biPlanes = 1;
			info.bmiHeader.biBitCount = 32;
			info.bmiHeader.biCompression = BI_RGB;
			bitmap.reset(CreateDIBSection(screen.get(), &info, DIB_RGB_COLORS, &pixels, nullptr, 0));
			if (bitmap == nullptr || pixels == nullptr)
			{
				LOG(LogWarning) << "ControlCenter: cannot allocate the capture bitmap: " << GetLastError();
				return false;
			}
			HGDIOBJ previous = SelectObject(memory.get(), bitmap.get());
			if (previous == nullptr || previous == HGDI_ERROR)
			{
				LOG(LogWarning) << "ControlCenter: cannot select the capture bitmap";
				return false;
			}
			SelectedBitmap selected{ memory.get(), previous };
			if (!BitBlt(memory.get(), 0, 0, width, height, screen.get(), area.left, area.top, SRCCOPY | CAPTUREBLT))
			{
				LOG(LogWarning) << "ControlCenter: screen capture failed: " << GetLastError();
				return false;
			}
			return true;
		}
	}   // namespace

	void setX11Mapped(SDL_Window*, bool)
	{
	}

	bool captureScreen(const std::string& path)
	{
		RECT area = {};
		if (!gameMonitor(area))
			return false;
		void* pixels = nullptr;
		BitmapPtr bitmap(nullptr, deleteBitmap);
		if (!captureDesktop(area, pixels, bitmap))
			return false;
		const int width = area.right - area.left;
		const int height = area.bottom - area.top;
		std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
		    SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_XRGB8888, pixels, width * 4), SDL_DestroySurface);
		if (surface == nullptr)
		{
			LOG(LogWarning) << "ControlCenter: cannot create the capture surface: " << SDL_GetError();
			return false;
		}
		if (!IMG_SavePNG(surface.get(), path.c_str()))
		{
			LOG(LogWarning) << "ControlCenter: cannot save the screen capture: " << SDL_GetError();
			return false;
		}
		return true;
	}
}   // namespace ControlCenterDetail
