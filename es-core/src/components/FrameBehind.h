#pragma once
#ifndef ES_CORE_COMPONENTS_FRAME_BEHIND_H
#define ES_CORE_COMPONENTS_FRAME_BEHIND_H

#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "renderers/Renderer.h"

// What the shader of the menus of a theme does behind a frame, such as a blur. The result is kept in a texture while
// the frame does not change.
class FrameBehind
{
  public:
	void set(const Renderer::ShaderInfo& shader, bool cacheable);
	void forget();
	void change(const Transform4x4f& place, const Vector2f& size, const Vector2f& corner, unsigned char opacity, bool isAnimated);

  private:
	static constexpr unsigned int NO_TEXTURE = static_cast<unsigned int>(-1);

	Renderer::ShaderInfo mShader;
	bool mIsKept = true;
	unsigned int mTexture = NO_TEXTURE;
};

#endif   // ES_CORE_COMPONENTS_FRAME_BEHIND_H
