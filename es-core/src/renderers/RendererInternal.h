#pragma once
#ifndef ES_CORE_RENDERER_INTERNAL_H
#define ES_CORE_RENDERER_INTERNAL_H

#include "math/Vector2i.h"
#include "renderers/Renderer.h"

#include <SDL3/SDL_video.h>

// Window geometry shared by the renderer translation units. The definitions
// live in RendererWindow.cpp; drawing and clipping only read them.
namespace Renderer
{
	// Internal geometry helpers shared by the window, screen and clip units.
	Rect screenToviewport(const Rect& rect);   // the same place if the screen has no margins
	void updateProjection();

	namespace Internal
	{
		extern SDL_Window* sdlWindow;
		extern int windowWidth;
		extern int windowHeight;
		extern int screenWidth;
		extern int screenHeight;
		extern int screenOffsetX;
		extern int screenOffsetY;
		extern int screenRotate;
		extern Vector2i screenMargin;
		extern int currentFrame;

		inline void syncWindowGeometry(SDL_Window* window, int width, int height)
		{
			sdlWindow = window;
			windowWidth = width;
			windowHeight = height;
		}
	}   // namespace Internal
}   // namespace Renderer

#endif   // ES_CORE_RENDERER_INTERNAL_H
