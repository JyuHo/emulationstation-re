// Compares the moves of the view of the systems of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldSystemStage.h"

#include "es_rust.h"

#include "utils/RustTexts.h"

#include <cstdio>
#include <memory>
#include <random>

using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// Moves in a view of the systems, with the time that passes
	class Pair
	{
	  public:
		Pair()
		    : mCount(1 + below(12)), mNew(es_systems_new(), es_systems_free), mSeen(*es_systems_seen(mNew.get())) {}

		void step()
		{
			const int what = below(40);
			if (what < 3)
				select();
			else if (what == 3)
				finish();
			else
			{
				const int time = below(10) == 0 ? 1 + below(2500) : 1 + below(40);
				mOld.update(time);
				apply(es_systems_update(mNew.get(), time));
			}
			compare();
		}

		int moves() const
		{
			return mOld.activated;
		}

	  private:
		void select()
		{
			static const char* const STYLES[] = { "auto", "fade", "fade & slide", "slide", "instant", "", "Fade" };
			static const float WAITS[] = { 0.0f, 2000.0f, 350.5f };
			const std::string chosen = STYLES[below(7)];
			const std::string byTheme = STYLES[below(7)];
			mCursor = below(mCount);
			const EsSystemsSelection selection = { mCursor, mCount, static_cast<float>(1 + below(900)), WAITS[below(3)], es_systems_transition(view(chosen), view(byTheme)), below(2) == 0, mInformation, below(4) == 0 };
			if (below(8) == 0)
			{
				mOld.mLastCursor = -1;
				es_systems_forget(mNew.get());
				check(es_systems_is_forgotten(mNew.get()), "forgotten");
			}
			const int last = mOld.mLastCursor;
			const std::string style = OldSystemView::transition(chosen, byTheme);
			const bool isPlaying = mOld.isAnimationPlaying(0);
			mOld.onCursorChanged(mCursor, mCount, style.empty() || style == "Fade" ? "instant" : style, selection.movesCarousel, selection.time, selection.informationWait, selection.hasStoryboard);
			const EsSystemsChange change = es_systems_select(mNew.get(), &selection);
			mSaid += change.isMoving ? 1 : 0;
			mActivated += change.isNew ? 1 : 0;
			mArrived += change.isInterrupted ? 1 : 0;
			check(!change.isMoving || change.last == last, "the last system");
			check(change.isInterrupted == (isPlaying && change.isNew), "a move that is not over");
		}

		void finish()
		{
			for (const int slot : { 0, 1, 2 })
				mOld.finishAnimation(slot);
			apply(es_systems_finish(mNew.get()));
		}

		void apply(const EsSystemsUpdate& update)
		{
			mArrived += update.isArrived ? 1 : 0;
			mTexts += update.isInformationGone ? 1 : 0;
			if (update.hasInformationOpacity)
				mInformation = update.informationOpacity;
		}

		void compare()
		{
			const OldSystemView::View& place = mOld.place;
			check(mSeen.carousel == place.mCamOffset && mSeen.extras == place.mExtrasCamOffset, "place of the systems");
			check(mSeen.fade == place.mExtrasFadeOpacity && mSeen.shift == place.mExtrasFadeMove && mSeen.fading == mOld.mExtrasFadeOldCursor, "fade of the extras");
			check(mInformation == mOld.infoOpacity, "information: " + std::to_string(mInformation) + " " + std::to_string(mOld.infoOpacity));
			check(mSaid == mOld.said && mActivated == mOld.activated && mArrived == mOld.arrived && mTexts == mOld.texts, "events");

			int32_t systems[4];
			const size_t shown = es_systems_visible(mNew.get(), mCursor, mCount, systems);
			check(std::vector<int>(systems, systems + shown) == OldSystemView::visible(place.mExtrasCamOffset, mCursor, mOld.mExtrasFadeOldCursor, mCount), "systems to update");
		}

		int mCount;
		int mCursor = 0;
		OldSystemStage mOld;
		std::unique_ptr<EsSystemStage, decltype(&es_systems_free)> mNew;
		const EsSystemsSeen& mSeen;
		uint8_t mInformation = 0;
		int mSaid = 0;
		int mActivated = 0;
		int mArrived = 0;
		int mTexts = 0;
	};

	void neighbours()
	{
		const int count = 1 + below(12);
		const int cursor = below(count + 2) - 1;
		int32_t systems[5];
		bool isNext[5];
		es_systems_neighbours(cursor, count, systems, isNext);
		const auto neighbours = OldSystemView::neighbours(cursor, count);
		for (int i = 0; i < 5; ++i)
			check(neighbours[i] == std::pair<int, bool>(systems[i], isNext[i]), "systems to load");

		std::vector<std::string> groups;
		const int kinds = 1 + below(4);
		while (static_cast<int>(groups.size()) < count)
			groups.insert(groups.end(), 1 + below(3), std::string(1, static_cast<char>('a' + below(kinds))));
		groups.resize(count);
		const auto labels = views(groups);
		for (int system = 0; system < count; ++system)
			for (const bool isForward : { true, false })
				check(static_cast<int>(es_systems_to_group({ labels.data(), labels.size() }, system, isForward)) == OldSystemView::toGroup(groups, system, isForward), "next group");
	}
}   // namespace

int main()
{
	int moves = 0;
	for (int i = 0; i < 3000; ++i)
	{
		Pair stage;
		for (int step = 0; step < 300; ++step)
			stage.step();
		moves += stage.moves();
	}
	check(moves > 20000, "too few moves");

	for (int i = 0; i < 100000; ++i)
		neighbours();

	if (failures == 0)
		printf("OK: the same as the C++ code, %d moves\n", moves);
	return failures == 0 ? 0 : 1;
}
