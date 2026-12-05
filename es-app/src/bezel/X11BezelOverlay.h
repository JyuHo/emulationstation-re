// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#pragma once

#include <filesystem>
#include <memory>

// A borderless, input-transparent window that draws a decoration PNG over a full-screen
// standalone emulator. X11 only, including Xwayland; create() returns null elsewhere.
class X11BezelOverlay
{
  public:
	static std::unique_ptr<X11BezelOverlay> create(const std::filesystem::path& image);
	~X11BezelOverlay();

	X11BezelOverlay(const X11BezelOverlay&) = delete;
	X11BezelOverlay& operator=(const X11BezelOverlay&) = delete;

	void setVisible(bool visible);

  private:
	struct Impl;
	explicit X11BezelOverlay(std::unique_ptr<Impl> impl);

	std::unique_ptr<Impl> mImpl;
};
