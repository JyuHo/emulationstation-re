#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_PICTURE_H
#define ES_CORE_COMPONENTS_RUST_PICTURE_H

#include "renderers/Renderer.h"

struct EsPictureLook;
struct EsWidgetVertex;

// Draws the picture or the video of a component that is written in Rust, with the texture that is bound
void drawRustPicture(const EsWidgetVertex* vertices, const EsPictureLook& look, Renderer::ShaderInfo& shader);

#endif   // ES_CORE_COMPONENTS_RUST_PICTURE_H
