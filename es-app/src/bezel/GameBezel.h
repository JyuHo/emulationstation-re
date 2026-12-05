// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>

class X11BezelOverlay;

// Draws a decoration over a standalone emulator once its window has had time to appear.
// Wayland uses the es-bezel-overlay helper (wlr-layer-shell); X11 uses an in-process override
// window. The control center temporarily hides the overlay while its own panel is above the game.
class GameBezel
{
  public:
	explicit GameBezel(std::filesystem::path image);
	~GameBezel();

	GameBezel(const GameBezel&) = delete;
	GameBezel& operator=(const GameBezel&) = delete;

	// The experimental backend is opt-in with ES_RE_STANDALONE_BEZEL=1 (the old
	// ES_RE_X11_BEZEL name is still accepted).
	static bool isEnabled();

	void tick();
	void setVisible(bool visible);

  private:
	enum class Backend
	{
		None,
		X11,
		Wayland,
	};

	bool spawnHelper();
	void stopHelper();
	std::string helperPath() const;
	void fallBackToX11();

	std::filesystem::path mImage;
	std::unique_ptr<X11BezelOverlay> mOverlay;
	std::chrono::steady_clock::time_point mStart;
	int mHelperPid = -1;
	Backend mBackend = Backend::None;
	bool mTried = false;
	bool mVisible = true;
};
