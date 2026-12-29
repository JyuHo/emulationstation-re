#pragma once
#ifndef ES_CORE_COMPONENTS_ANIMATED_IMAGE_COMPONENT_H
#define ES_CORE_COMPONENTS_ANIMATED_IMAGE_COMPONENT_H

#include "components/RustComponent.h"

struct AnimationFrame
{
	std::string path;
	int time;
};

struct AnimationDef
{
	AnimationFrame* frames;
	size_t frameCount;
	bool loop;
};

// A picture that shows its frames one after the other. It is written in Rust:
// rust/es-utils/src/animated_image.rs
class AnimatedImageComponent : public RustComponent
{
  public:
	explicit AnimatedImageComponent(Window* window);

	void load(const AnimationDef* def);   // no reference to def is kept after loading is complete

	void reset();   // set to frame 0
};

#endif // ES_CORE_COMPONENTS_ANIMATED_IMAGE_COMPONENT_H
