#pragma once
#ifndef ES_CORE_COMPONENTS_MENU_SCREEN_H
#define ES_CORE_COMPONENTS_MENU_SCREEN_H

#include "es_rust.h"
#include "renderers/Renderer.h"

// The screen, for the rules of the size of the menus. They are in Rust: rust/es-utils/src/menu_layout.rs.
inline EsMenuScreen menuScreen()
{
	return { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
}

#endif   // ES_CORE_COMPONENTS_MENU_SCREEN_H
