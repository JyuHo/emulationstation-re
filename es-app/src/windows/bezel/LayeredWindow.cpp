// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "LayeredWindow.h"

#include "Log.h"

#include <windows.h>

#include <memory>
#include <type_traits>

namespace
{
	const wchar_t* const WINDOW_CLASS = L"ES_RE_BEZEL_OVERLAY";

	void destroyWindow(HWND window)
	{
		DestroyWindow(window);
	}

	using WindowPtr = std::unique_ptr<std::remove_pointer_t<HWND>, void (*)(HWND)>;

	// The manifest is per-monitor DPI aware, so the monitor coordinates are physical pixels.
	bool gameMonitor(RECT& area)
	{
		HMONITOR monitor = MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTONEAREST);
		if (monitor == nullptr)
			monitor = MonitorFromWindow(nullptr, MONITOR_DEFAULTTOPRIMARY);
		MONITORINFO info = {};
		info.cbSize = sizeof(info);
		if (monitor == nullptr || !GetMonitorInfoW(monitor, &info))
		{
			LOG(LogWarning) << "LayeredWindow: cannot find the screen of the game: " << GetLastError();
			return false;
		}
		area = info.rcMonitor;
		return true;
	}

	DWORD processInFront()
	{
		DWORD process = 0;
		GetWindowThreadProcessId(GetForegroundWindow(), &process);
		return process;
	}

	bool registerWindowClass(HINSTANCE instance)
	{
		WNDCLASSEXW windowClass = {};
		windowClass.cbSize = sizeof(windowClass);
		windowClass.lpfnWndProc = DefWindowProcW;
		windowClass.hInstance = instance;
		windowClass.lpszClassName = WINDOW_CLASS;
		if (RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
			return true;
		LOG(LogWarning) << "LayeredWindow: cannot register the window class: " << GetLastError();
		return false;
	}
}   // namespace

struct BezelOverlay::Impl
{
	HWND window = nullptr;
	DWORD game = 0;         // its process
	bool visible = false;   // wanted by ES
};

BezelOverlay::BezelOverlay(std::unique_ptr<Impl> impl)
    : mImpl(std::move(impl))
{
}

BezelOverlay::~BezelOverlay()
{
	if (mImpl != nullptr && mImpl->window != nullptr)
		DestroyWindow(mImpl->window);
}

std::unique_ptr<BezelOverlay> BezelOverlay::create(const std::filesystem::path& image)
{
	RECT area = {};
	if (!gameMonitor(area))
		return nullptr;
	const int width = area.right - area.left;
	const int height = area.bottom - area.top;
	if (width <= 0 || height <= 0)
	{
		LOG(LogWarning) << "LayeredWindow: invalid screen size";
		return nullptr;
	}

	HINSTANCE instance = GetModuleHandleW(nullptr);
	if (!registerWindowClass(instance))
		return nullptr;
	const DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
	WindowPtr window(CreateWindowExW(exStyle, WINDOW_CLASS, L"", WS_POPUP, area.left, area.top, width, height, nullptr, nullptr, instance, nullptr), destroyWindow);
	if (window == nullptr)
	{
		LOG(LogWarning) << "LayeredWindow: cannot create the decoration window: " << GetLastError();
		return nullptr;
	}

	const std::unique_ptr<BezelPicture> picture = BezelPicture::create(image, width, height);
	if (picture == nullptr)
		return nullptr;
	POINT source = { 0, 0 };
	POINT destination = { area.left, area.top };
	SIZE size = { width, height };
	BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	// Exclusive fullscreen bypasses the desktop, so this cannot cover such a game.
	if (!UpdateLayeredWindow(window.get(), nullptr, &destination, &size, picture->device(), &source, 0, &blend, ULW_ALPHA))
	{
		LOG(LogWarning) << "LayeredWindow: cannot show the decoration: " << GetLastError();
		return nullptr;
	}

	auto impl = std::make_unique<Impl>();
	impl->window = window.release();
	impl->game = processInFront();
	LOG(LogInfo) << "LayeredWindow: " << image << " over " << width << "x" << height;
	return std::unique_ptr<BezelOverlay>(new BezelOverlay(std::move(impl)));
}

bool BezelOverlay::isGameInFront()
{
	const DWORD process = processInFront();
	return process != 0 && process != GetCurrentProcessId();
}

void BezelOverlay::setVisible(bool visible)
{
	mImpl->visible = visible;
	follow();
}

void BezelOverlay::follow()
{
	const DWORD process = processInFront();
	if (process == 0)
		return;   // between two windows

	if (mImpl->visible && process == mImpl->game)
		SetWindowPos(mImpl->window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
	else
		ShowWindow(mImpl->window, SW_HIDE);
}
