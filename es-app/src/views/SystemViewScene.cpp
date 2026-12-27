#include "views/SystemView.h"

#include "components/RustCanvas.h"
#include "renderers/Renderer.h"
#include "views/SystemViewDrawnExtras.h"

#include <algorithm>

// Rust gives what the view of the systems draws, in its order: the extras of each layer, the carousel and the
// information, with the extras that fade or move and the part of the screen where each system is
// (rust/es-utils/src/system_extras.rs). Only the systems that can be seen are drawn.

namespace
{
	bool isSystemSeen(const float* place, const float* size)
	{
		return Renderer::isVisibleOnScreen(Renderer::getScreenRect(rustTransform(place), Vector2f(size[0], size[1])));
	}

	void addStep(void* out, const EsSystemsStep* step)
	{
		static_cast<std::vector<EsSystemsStep>*>(out)->push_back(*step);
	}
}   // namespace

std::vector<int32_t> SystemView::visibleSystems() const
{
	int32_t systems[4];
	const size_t count = es_systems_visible(mStage.get(), mCarousel.getCursorIndex(), (int)mEntries.size(), systems);
	return std::vector<int32_t>(systems, systems + count);
}

EsSystemsScene SystemView::scene(const Transform4x4f& trans)
{
	EsSystemsScene scene = {
		.place = {},
		.size = { mSize.x(), mSize.y() },
		.screen = { Renderer::getScreenWidth(), Renderer::getScreenHeight() },
		.cursor = mCarousel.getCursorIndex(),
		.count = (int)mEntries.size(),
		.carouselLayer = mCarousel.getZIndex(),
		.informationLayer = mSystemInfo.getZIndex(),
		.isHorizontal = mExtraTransitionHorizontal,
		.isShown = isShowing()
	};
	std::copy_n(rustNumbers(trans), 16, scene.place);
	return scene;
}

std::vector<EsSystemsStep> SystemView::steps(const Transform4x4f& trans)
{
	const bool isFade = es_systems_seen(mStage.get())->fade != 0.0f;
	std::vector<DrawnExtras> extras;
	std::vector<EsSystemExtras> systems;
	extras.reserve(4);
	for (const int32_t system : visibleSystems())
	{
		extras.emplace_back(mEntries[system].backgroundExtras, isFade);
		systems.push_back({ system, extras.back().view() });
	}

	std::vector<EsSystemsStep> steps;
	const EsSystemsScene seen = scene(trans);
	es_systems_draw(mStage.get(), &seen, { systems.data(), systems.size() }, isSystemSeen, &steps, addStep);
	return steps;
}
