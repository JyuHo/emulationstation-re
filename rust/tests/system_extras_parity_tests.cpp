// Compares what the view of the systems draws in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldSystemExtras.h"

#include "es_rust_systems.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <memory>
#include <random>

using OldSystemExtras::Extra;
using OldSystemExtras::Extras;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	Extras randomExtras()
	{
		static const std::string values[] = { "", "a.png", "b.png", "c.png", "text" };
		static const float layers[] = { 0, 10, 40, 45, 50, 99 };
		Extras extras;
		for (int i = below(7); i > 0; --i)
			extras.push_back({ values[below(std::size(values))], static_cast<EsExtraKind>(below(3)), layers[below(6)], false, below(5) == 0, below(4) == 0, false });
		for (Extra& extra : extras)
			extra.isWall = extra.kind == EsExtraKind::Picture && below(4) == 0;
		return extras;
	}

	std::vector<EsExtra> toRust(const Extras& extras)
	{
		std::vector<EsExtra> items;
		for (const Extra& extra : extras)
			items.push_back({ Utils::RustText::view(extra.value), extra.zIndex, extra.kind, extra.isStatic, extra.isBackground, extra.isWall });
		return items;
	}

	int currentScreen[2];

	bool isSeen(const float* place, const float* size)
	{
		Transform4x4f trans = Transform4x4f::Identity();
		std::copy_n(place, 16, &trans.r0().x());
		return OldSystemExtras::View::isVisible(trans, Vector2f(size[0], size[1]), currentScreen);
	}

	// Writes the steps as the old code does
	void addStep(void* out, const EsSystemsStep* step)
	{
		auto& recorder = *static_cast<OldSystemExtras::View*>(out);
		Transform4x4f place = Transform4x4f::Identity();
		std::copy_n(step->place, 16, &place.r0().x());
		switch (step->kind)
		{
		case EsSystemsStepKind::Clip:
			recorder.clip(step->area[0], step->area[1], step->area[2], step->area[3]);
			break;
		case EsSystemsStepKind::EndOfClip:
			recorder.drawn.emplace_back("end");
			break;
		case EsSystemsStepKind::Extra:
			recorder.extra(static_cast<int>(step->system), step->extra, place, step->opacity);
			break;
		case EsSystemsStepKind::Backgrounds:
			recorder.drawn.emplace_back("backgrounds");
			break;
		case EsSystemsStepKind::Carousel:
			recorder.drawn.emplace_back("carousel");
			break;
		case EsSystemsStepKind::Information:
			recorder.drawn.emplace_back("information");
			break;
		}
	}

	// A stage somewhere in a move, from a system to another
	class Moving
	{
	  public:
		Moving(int count, int cursor)
		    : stage(es_systems_new(), es_systems_free)
		{
			go(count, below(count), ES_SYSTEMS_INSTANT);
			es_systems_finish(stage.get());
			go(count, cursor, static_cast<EsSystemsTransition>(below(4)));
			es_systems_update(stage.get(), below(5) == 0 ? 500 : below(300));
		}

		std::unique_ptr<EsSystemStage, decltype(&es_systems_free)> stage;

	  private:
		void go(int count, int cursor, EsSystemsTransition transition)
		{
			const EsSystemsSelection selection = { cursor, count, 400.0f, 0.0f, transition, true, 0, false };
			es_systems_select(stage.get(), &selection);
		}
	};

	size_t checkDrawing()
	{
		const int count = 1 + below(5);
		const int cursor = below(count);
		const Moving moving(count, cursor);
		const EsSystemsSeen& seen = *es_systems_seen(moving.stage.get());

		OldSystemExtras::View old;
		for (int i = 0; i < count; ++i)
			old.mEntries.push_back(randomExtras());
		currentScreen[0] = old.screen[0] = 320 + below(3000);
		currentScreen[1] = old.screen[1] = 240 + below(2000);
		old.mSize = Vector2f(static_cast<float>(old.screen[0]) + (below(3) == 0 ? 0.4f : 0.0f), static_cast<float>(old.screen[1]));
		old.mCursor = cursor;
		old.mExtrasCamOffset = seen.extras;
		old.mExtrasFadeOpacity = seen.fade;
		old.mExtrasFadeMove = seen.shift;
		old.mExtrasFadeOldCursor = seen.fading;
		old.mExtraTransitionHorizontal = below(2) == 0;
		old.isShowing = below(6) != 0;
		old.carouselZIndex = below(3) == 0 ? 50.0f : 40.0f;
		old.infoZIndex = below(3) == 0 ? 40.0f : 50.0f;

		Transform4x4f trans = Transform4x4f::Identity();
		if (below(4) == 0)
			trans.translate(Vector3f(static_cast<float>(below(4000) - 2000) / 7.0f, static_cast<float>(below(4000) - 2000) / 7.0f, 0));
		old.render(trans);

		EsSystemsScene scene = { {}, { old.mSize.x(), old.mSize.y() }, { old.screen[0], old.screen[1] }, cursor, count, old.carouselZIndex, old.infoZIndex, old.mExtraTransitionHorizontal, old.isShowing };
		std::copy_n(&trans.r0().x(), 16, scene.place);
		int32_t visible[4];
		const size_t shown = es_systems_visible(moving.stage.get(), cursor, count, visible);
		std::vector<std::vector<EsExtra>> items;
		std::vector<EsSystemExtras> systems;
		for (size_t i = 0; i < shown; ++i)
			items.push_back(toRust(old.mEntries[visible[i]]));
		for (size_t i = 0; i < shown; ++i)
			systems.push_back({ visible[i], { items[i].data(), items[i].size() } });

		OldSystemExtras::View now;
		es_systems_draw(moving.stage.get(), &scene, { systems.data(), systems.size() }, isSeen, &now, addStep);
		check(now.drawn == old.drawn, "what is drawn");
		if (now.drawn != old.drawn && failures <= 3)
			for (size_t i = 0; i < std::max(now.drawn.size(), old.drawn.size()); ++i)
				if (i >= now.drawn.size() || i >= old.drawn.size() || now.drawn[i] != old.drawn[i])
				{
					printf("  before: %s\n  now:    %s\n", i < old.drawn.size() ? old.drawn[i].c_str() : "-", i < now.drawn.size() ? now.drawn[i].c_str() : "-");
					break;
				}
		return seen.fade != 0.0f ? 1 : 0;
	}
}   // namespace

int main()
{
	size_t fades = 0;
	for (int i = 0; i < 150000; ++i)
		fades += checkDrawing();
	check(fades > 20000, "too few fades");

	if (failures == 0)
		printf("OK: the same as the C++ code, %zu fades\n", fades);
	return failures == 0 ? 0 : 1;
}
