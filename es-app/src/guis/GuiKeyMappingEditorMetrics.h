#pragma once

#include "math/Misc.h"
#include "renderers/Renderer.h"

// Width shared by the editor and its rows, so both compute their columns from
// the same reference. Full-screen menus keep the screen width.
#define WINDOW_WIDTH (float)Math::max((int)Renderer::getScreenHeight(), (int)(Renderer::getScreenWidth() * 0.73f))
