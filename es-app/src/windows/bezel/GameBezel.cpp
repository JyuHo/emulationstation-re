// TODO: the decorations of the standalone emulators on Windows
#include "bezel/GameBezel.h"

#include "bezel/X11BezelOverlay.h"

GameBezel::GameBezel(std::filesystem::path image)
    : mImage(std::move(image)), mStart(std::chrono::steady_clock::now())
{
}

GameBezel::~GameBezel() = default;

bool GameBezel::isEnabled()
{
	return false;
}

void GameBezel::tick() {}

void GameBezel::setVisible(bool visible)
{
	mVisible = visible;
}
