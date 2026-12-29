// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "bezel/GameBezel.h"

#include "LayeredWindow.h"
#include "Log.h"
#include "es_rust_windows_game.h"

#include <cstdlib>
#include <cstring>

bool GameBezel::isEnabled()
{
	const char* value = std::getenv("ES_RE_STANDALONE_BEZEL");
	if (value == nullptr || *value == '\0')
		value = std::getenv("ES_RE_X11_BEZEL");
	if (value != nullptr && *value != '\0')
		return std::strcmp(value, "0") != 0;
	return true;
}

void GameBezel::tick()
{
	if (!mTried)
	{
		// the screen of the decoration is the one of the game
		if (std::chrono::steady_clock::now() - mStart < std::chrono::milliseconds(750) || !es_game_is_in_front())
			return;
		mTried = true;
		mOverlay = BezelOverlay::create(mImage);
		if (mOverlay != nullptr)
		{
			mOverlay->setVisible(mVisible);
			LOG(LogInfo) << "GameBezel: Windows overlay " << mImage;
		}
		else
			LOG(LogWarning) << "GameBezel: no external bezel for " << mImage;
		return;
	}

	if (mOverlay != nullptr)
		mOverlay->follow();
}

void GameBezel::setVisible(bool visible)
{
	mVisible = visible;
	if (mOverlay != nullptr)
		mOverlay->setVisible(visible);
}
