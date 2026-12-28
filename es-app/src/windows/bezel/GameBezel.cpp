// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "bezel/GameBezel.h"

#include "LayeredWindow.h"

#include <utility>

GameBezel::GameBezel(std::filesystem::path image)
    : mImage(std::move(image)), mStart(std::chrono::steady_clock::now())
{
}

GameBezel::~GameBezel() = default;
