#include "components/AnimatedImageComponent.h"

#include "es_rust_busy.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "Log.h"

#include <cassert>
#include <vector>

AnimatedImageComponent::AnimatedImageComponent(Window* window)
    : RustComponent(window)
{
	es_animated_image_init(state(), TextureResource::all());
}

void AnimatedImageComponent::load(const AnimationDef* def)
{
	assert(def->frameCount >= 1);

	std::vector<EsAnimationFrame> frames;
	frames.reserve(def->frameCount);
	for (size_t i = 0; i < def->frameCount; i++)
	{
		if (def->frames[i].path.empty() || !ResourceManager::getInstance()->fileExists(def->frames[i].path))
		{
			LOG(LogError) << "Missing animation frame " << i << " (\"" << def->frames[i].path << "\")";
			continue;
		}
		frames.push_back({ Utils::RustText::view(def->frames[i].path), def->frames[i].time });
	}
	es_animated_image_load(state(), { frames.data(), frames.size() }, def->loop);
}

void AnimatedImageComponent::reset()
{
	es_animated_image_reset(state());
}
