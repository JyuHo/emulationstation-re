#pragma once
#ifndef ES_CORE_RENDERER_INTERNAL_H
#define ES_CORE_RENDERER_INTERNAL_H

#include "es_rust.h"
#include "renderers/Renderer.h"

#include <SDL3/SDL_video.h>

struct EsGl;

// What the renderer translation units share: the window with its context, and
// the drawing in Rust.
namespace Renderer
{
	namespace Internal
	{
		extern SDL_Window* sdlWindow;
		extern EsScreen screen;    // the window, and the size, the place, the margins and the turns of the screen in it
		extern int currentFrame;   // how many times the window was shown

		void setupWindow();   // before the window is made
		void createContext();
		void destroyContext();

		EsGl* drawing();   // it is there without a window too, but nothing is then drawn
		bool openDrawing();
	}   // namespace Internal
}   // namespace Renderer

#endif   // ES_CORE_RENDERER_INTERNAL_H
