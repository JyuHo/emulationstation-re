// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#pragma once

#include <windows.h>

#include <filesystem>
#include <memory>

// A click-through topmost window that shows a stretched decoration PNG over the game's screen.
class BezelOverlay
{
  public:
	static std::unique_ptr<BezelOverlay> create(const std::filesystem::path& image);
	~BezelOverlay();

	BezelOverlay(const BezelOverlay&) = delete;
	BezelOverlay& operator=(const BezelOverlay&) = delete;

	// False while the window of ES is still the one in front
	static bool isGameInFront();

	void setVisible(bool visible);
	void follow();   // above the game, and hidden while the player is in another program

  private:
	struct Impl;
	explicit BezelOverlay(std::unique_ptr<Impl> impl);

	std::unique_ptr<Impl> mImpl;
};

// The stretched, premultiplied BGRA pixels of a decoration, kept in a DIB for UpdateLayeredWindow.
class BezelPicture
{
  public:
	static std::unique_ptr<BezelPicture> create(const std::filesystem::path& image, int width, int height);
	~BezelPicture();

	BezelPicture(const BezelPicture&) = delete;
	BezelPicture& operator=(const BezelPicture&) = delete;

	HDC device() const;

  private:
	struct Impl;
	explicit BezelPicture(std::unique_ptr<Impl> impl);

	std::unique_ptr<Impl> mImpl;
};
