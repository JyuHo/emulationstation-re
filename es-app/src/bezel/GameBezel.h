// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#pragma once

#include <chrono>
#include <filesystem>
#include <memory>

class X11BezelOverlay;

// Draws a decoration over a standalone emulator once its window has had time to appear.
// The overlay is independent of the emulator process; the control center temporarily hides it
// while its own panel is above the game.
class GameBezel
{
  public:
	explicit GameBezel(std::filesystem::path image);
	~GameBezel();

	GameBezel(const GameBezel&) = delete;
	GameBezel& operator=(const GameBezel&) = delete;

	void tick();
	void setVisible(bool visible);

  private:
	std::filesystem::path mImage;
	std::unique_ptr<X11BezelOverlay> mOverlay;
	std::chrono::steady_clock::time_point mStart;
	bool mTried = false;
	bool mVisible = true;
};
