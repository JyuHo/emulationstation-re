// Compares how the details of a game come and go in Rust with the C++ code it replaced (reference/). All the cases are
// tried. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldDetailsMotion.h"

#include "es_rust_details_motion.h"

#include <cstdio>

namespace
{
	int failures = 0;
	int checks = 0;

	void check(const std::string& now, const std::string& before, const std::string& what)
	{
		++checks;
		if (now != before && ++failures <= 10)
			printf("FAILED %s: \"%s\" instead of \"%s\"\n", what.c_str(), now.c_str(), before.c_str());
	}

	bool bit(int number, int place)
	{
		return ((number >> place) & 1) != 0;
	}

	// What DetailedContainer::handleStoryBoard does
	std::string play(const EsStories& stories, bool comes, int by)
	{
		static const char* const NAMES[] = { "", "activate", "activateNext", "activatePrev", "deactivate", "deactivateNext", "deactivatePrev", "open", "" };
		const EsStory story = es_details_story(&stories, comes, by);
		return story == EsStory::None ? "" : "deselect " + std::to_string(comes) + " play " + NAMES[static_cast<int>(story)];
	}

	// What DetailedContainer::updateAppearance does
	std::string appear(bool& isShown, const EsStories& stories, bool hasGame, bool isClearing, bool isReplaced, bool isOnlyMedia)
	{
		const EsDetailsChange change = es_details_change(isShown, hasGame, isClearing, isOnlyMedia);
		std::string done = change.startsStories ? "start " : "";
		if (change.clears)
			done += "clear";
		if (!change.moves)
			return done;

		isShown = hasGame;
		switch (es_details_motion(&stories, hasGame, isReplaced))
		{
		case EsDetailsMotion::Fade:
			return done + "fade " + std::to_string(es_details_fade_time(hasGame, isReplaced));
		case EsDetailsMotion::Story:
			return done + "story";
		case EsDetailsMotion::Hide:
			return done + "hide";
		}
		return done;
	}

	void checkComponent(int has)
	{
		const EsStories stories = { bit(has, 0), bit(has, 1), bit(has, 2), bit(has, 3), bit(has, 4), bit(has, 5), bit(has, 6), bit(has, 7), bit(has, 8) };
		static const char* const NAMES[] = { "activate", "activateNext", "activatePrev", "deactivate", "deactivateNext", "deactivatePrev", "open", "" };
		OldDetailsMotion::Component old = { {}, bit(has, 8) };
		for (int i = 0; i < 8; ++i)
			if (bit(has, i))
				old.storyboards.insert(NAMES[i]);

		for (const bool comes : { true, false })
			for (const int by : { -12, -1, 0, 1, 7 })
				check(play(stories, comes, by), OldDetailsMotion::handleStoryBoard(old, comes, by), "storyboard");

		check(std::to_string(es_details_has_activation(&stories)), std::to_string(OldDetailsMotion::hasActivationStoryboard(old)), "has an activation");

		for (int state = 0; state < 32; ++state)
		{
			bool isShown = bit(state, 0);
			bool wasShown = isShown;
			const std::string now = appear(isShown, stories, bit(state, 1), bit(state, 2), bit(state, 3), bit(state, 4));
			check(now, OldDetailsMotion::updateAppearance(wasShown, old, bit(state, 1), bit(state, 2), bit(state, 3), bit(state, 4)), "appearance");
			check(std::to_string(isShown), std::to_string(wasShown), "details that are shown");
		}
	}

	void checkHost()
	{
		static const char* const NAMES[] = { "update", "keep", "replace" };
		for (int state = 0; state < 16; ++state)
			for (const int by : { -2, 0, 1 })
			{
				// a list is only cleared without a game
				if (bit(state, 1) && bit(state, 2))
					continue;
				const auto selected = es_details_select(bit(state, 0), bit(state, 1), by, bit(state, 3));
				check(NAMES[static_cast<int>(selected)], OldDetailsMotion::updateControls(bit(state, 0), bit(state, 1), bit(state, 2), by, bit(state, 3)), "selected game");
			}

		for (int index = 1; index < 10; ++index)
			for (const bool isMoving : { true, false })
				check(std::to_string(es_details_is_over(isMoving, index - 1)), std::to_string(OldDetailsMotion::isOver(isMoving, index)), "old details");
	}
}   // namespace

int main()
{
	for (int has = 0; has < 512; ++has)
		checkComponent(has);
	checkHost();

	if (failures == 0)
		printf("OK: the same as the C++ code, %d checks\n", checks);
	return failures == 0 ? 0 : 1;
}
