#pragma once
#ifndef RUST_TESTS_STORY_CLOCK_H
#define RUST_TESTS_STORY_CLOCK_H

// The monotonic clock of a story goes ten times faster, for ES and for libcurl: what waits for a minute waits for six
// seconds. The date does not change.
namespace StoryClock
{
	constexpr int SPEED = 10;

	// Much later, at once
	void jump(int seconds);
}   // namespace StoryClock

#endif   // RUST_TESTS_STORY_CLOCK_H
