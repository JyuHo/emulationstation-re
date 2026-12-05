// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "bezel/GameBezel.h"

#include "Log.h"
#include "bezel/X11BezelOverlay.h"

GameBezel::GameBezel(std::filesystem::path image)
    : mImage(std::move(image)), mStart(std::chrono::steady_clock::now())
{
}

GameBezel::~GameBezel() = default;

void GameBezel::tick()
{
	if (mTried || std::chrono::steady_clock::now() - mStart < std::chrono::milliseconds(750))
		return;

	mTried = true;
	mOverlay = X11BezelOverlay::create(mImage);
	if (mOverlay == nullptr)
		LOG(LogWarning) << "GameBezel: no external bezel for " << mImage;
	else
		mOverlay->setVisible(mVisible);
}

void GameBezel::setVisible(bool visible)
{
	mVisible = visible;
	if (mOverlay != nullptr)
		mOverlay->setVisible(visible);
}
