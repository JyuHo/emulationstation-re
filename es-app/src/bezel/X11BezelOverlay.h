// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#pragma once

#include <filesystem>
#include <memory>

// A borderless, input-transparent window that draws a decoration PNG over a full-screen
// standalone emulator. X11 only, including Xwayland; create() returns null elsewhere.
class BezelOverlay
{
  public:
	static std::unique_ptr<BezelOverlay> create(const std::filesystem::path& image);
	~BezelOverlay();

	BezelOverlay(const BezelOverlay&) = delete;
	BezelOverlay& operator=(const BezelOverlay&) = delete;

	void setVisible(bool visible);

  private:
	struct Impl;
	explicit BezelOverlay(std::unique_ptr<Impl> impl);

	std::unique_ptr<Impl> mImpl;
};
