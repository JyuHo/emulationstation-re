#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_PICTURE_H
#define ES_CORE_COMPONENTS_RUST_PICTURE_H

#include "renderers/Renderer.h"

#include <vector>

struct EsPictureLook;
struct EsWidgetVertex;

// Draws the picture or the video of a component that is written in Rust, with the texture that is bound
class RustPicture
{
  public:
	void draw(const EsWidgetVertex* vertices, const EsPictureLook& look, Renderer::ShaderInfo& shader);

  private:
	std::vector<Renderer::Vertex> mCut;   // what is seen of it, with round corners
	std::vector<float> mCutPlace;
};

#endif   // ES_CORE_COMPONENTS_RUST_PICTURE_H
