// Compares the stage of the views of Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldStage.h"

#include "es_rust_stage.h"

#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <random>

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

	const char* const STYLES[] = { "", "auto", "fade", "fast fade", "slide", "fast slide", "fade & slide", "instant", "other" };

	Vector3f randomPlace()
	{
		return { static_cast<float>(below(6) * Renderer::getScreenWidth()), static_cast<float>(below(3) * Renderer::getScreenHeight()), 0 };
	}

	struct Counts
	{
		int games = 0;
		int fades = 0;
		int seen = 0;
	};

	class Pair
	{
	  public:
		Pair()
		    : mNew(es_stage_new(), es_stage_free), mSeen(*es_stage_seen(mNew.get())) {}

		void step(Counts& counts)
		{
			const int what = below(100);
			if (what < 6 && (!mSeen.isLocked || below(20) == 0))
				go();
			else if (what < 8 && !mSeen.isLocked)
				launch();
			else if (what == 8 && !mSeen.isLocked)
				move();
			else if (what == 9 && !mSeen.isLocked)
			{
				mOld.cancelAnimation(0);
				es_stage_stop(mNew.get());
			}
			else
				update();

			compare(counts);
			counts.games = mBack;
			counts.fades += mSeen.fade > 0 && mSeen.fade < 1 ? 1 : 0;
		}

	  private:
		void go()
		{
			const Vector3f place = below(4) == 0 ? Vector3f(-mOld.mCamera.translation()) : randomPlace();
			const int transition = below(3);
			mOld.playViewTransition(place, transition);
			if (es_stage_go(mNew.get(), &place.x(), static_cast<EsViewTransition>(transition)))
				++mArrived;
		}

		void launch()
		{
			const std::string games = STYLES[below(9)];
			const std::string lists = STYLES[below(9)];
			const bool isInstant = below(8) == 0;
			const auto style = es_launch_style(Utils::RustText::view(games), Utils::RustText::view(lists), isInstant);

			const Vector3f center(static_cast<float>(below(1920)), static_cast<float>(below(1080)), 0);
			const Vector2f size = below(6) == 0 ? Vector2f(0, 0) : Vector2f(static_cast<float>(below(2200)), static_cast<float>(below(1200)));
			const Vector3f view = randomPlace();
			mIsBiosMissing = below(3) == 0;
			const EsStageLaunch launch = { { view.x(), view.y(), view.z() }, { center.x(), center.y(), center.z() }, { size.x(), size.y() },
				{ static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) }, style };
			const bool oldSplash = mOld.launch(OldStage::style(games, lists, isInstant), center, size, view, mIsBiosMissing);
			check(es_stage_launch(mNew.get(), &launch) == oldSplash, "picture with " + games + " " + lists);
			mArrived = mOld.arrived;   // leaveForGame changes the help if the view was not there yet
		}

		void move()
		{
			const auto x = static_cast<float>(below(6) * Renderer::getScreenWidth());
			if (below(2) == 0)
			{
				mOld.mCamera.translation().x() = -x;
				es_stage_put(mNew.get(), x);
				return;
			}
			mOld.mCamera.translation().x() -= x;
			es_stage_follow(mNew.get(), x);
		}

		void update()
		{
			const int time = below(30) == 0 ? below(900) : below(40);
			const float screen[] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
			mOld.update(time);
			switch (es_stage_update(mNew.get(), time, screen))
			{
			case ES_STAGE_ARRIVED:
				++mArrived;
				break;
			case ES_STAGE_READY:
				++mReady;
				es_stage_come_back(mNew.get(), !mIsBiosMissing);
				break;
			case ES_STAGE_BACK:
				++mBack;
				mArrived = mOld.arrived;   // comeBackFromGame changes the help too
				break;
			case ES_STAGE_NOTHING:
				break;
			}
		}

		void compare(Counts& counts)
		{
			const float* camera = &mOld.mCamera.r0().x();
			bool same = true;
			for (int i = 0; i < 16; ++i)
				same = same && camera[i] == mSeen.camera[i];
			check(same, "camera: " + std::to_string(camera[12]) + " " + std::to_string(mSeen.camera[12]));
			check(mOld.mFadeOpacity == mSeen.fade, "fade: " + std::to_string(mOld.mFadeOpacity) + " " + std::to_string(mSeen.fade));
			check(mOld.isAnimationPlaying(0) == mSeen.isMoving && mOld.mLockInput == mSeen.isLocked, "state");
			check(mOld.helpOpacity() == es_stage_help_opacity(mNew.get()), "help");
			check(mOld.arrived == mArrived && mOld.ready == mReady && mOld.back == mBack, "events: " + std::to_string(mOld.arrived - mArrived) + " " + std::to_string(mOld.ready - mReady) + " " + std::to_string(mOld.back - mBack));

			const Vector3f place = randomPlace();
			const Vector2f size(static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()));
			const bool isSeen = OldStage::shows(mOld.mCamera, place, size);
			check(es_stage_shows(mSeen.camera, &place.x(), &size.x(), &size.x()) == isSeen, "seen");
			counts.seen += isSeen ? 1 : 0;
		}

		OldStage mOld;
		std::unique_ptr<EsStage, decltype(&es_stage_free)> mNew;
		const EsStageSeen& mSeen;
		int mArrived = 0;
		int mReady = 0;
		int mBack = 0;
		bool mIsBiosMissing = false;
	};
}   // namespace

int main()
{
	Counts total;
	for (int i = 0; i < 400; ++i)
	{
		Renderer::screen[0] = i % 2 == 0 ? 1920 : 1366;
		Renderer::screen[1] = i % 3 == 0 ? 1080 : 768;
		Pair stage;
		Counts counts;
		for (int step = 0; step < 2000; ++step)
			stage.step(counts);
		total.games += counts.games;
		total.fades += counts.fades;
		total.seen += counts.seen;
	}
	check(total.games > 2000 && total.fades > 20000 && total.seen > 20000, "too few cases");
	printf("%d games, %d frames of a fade, %d views seen\n", total.games, total.fades, total.seen);
	if (failures == 0)
		puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
