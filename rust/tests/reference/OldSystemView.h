#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_VIEW_H
#define ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_VIEW_H

// The moves of SystemView before Rust. Only for the tests.

#include "math/Misc.h"

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace OldSystemView
{
	inline std::string transition(const std::string& chosen, const std::string& defaultTransition)
	{
		std::string transition_style = chosen;
		if (transition_style == "auto")
		{
			if (defaultTransition == "instant" || defaultTransition == "fade" || defaultTransition == "slide" || defaultTransition == "fade & slide")
				transition_style = defaultTransition;
			else
				transition_style = "slide";
		}
		return transition_style;
	}

	struct View
	{
		float mCamOffset = 0, mExtrasCamOffset = 0, mExtrasFadeOpacity = 0, mExtrasFadeMove = 0;

		// Returns the time of the move
		float move(const std::string& transition_style, float startPos, float endPos, float posMax, bool move_carousel, float t, float transitionSpeed)
		{
			float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
			if (f < 0)
				f += posMax;
			if (f >= posMax)
				f -= posMax;

			mCamOffset = move_carousel ? f : endPos;
			if (transition_style == "fade" || transition_style == "fade & slide")
			{
				mExtrasFadeOpacity = Math::lerp(1, 0, Math::easeOutQuint(t));
				if (transition_style == "fade & slide")
					mExtrasFadeMove = Math::lerp(1, 0, Math::easeOutCubic(t));
				mExtrasCamOffset = endPos;
				return transitionSpeed;
			}
			if (transition_style == "slide")
			{
				mExtrasCamOffset = f;
				return transitionSpeed;
			}
			mExtrasCamOffset = endPos;
			return move_carousel ? transitionSpeed : 1;
		}
	};

	inline float shift(int mExtrasFadeOldCursor, int mCursor, int count, float mExtrasFadeMove)
	{
		float mvs = 48.0f;
		if ((mExtrasFadeOldCursor < mCursor && !(mExtrasFadeOldCursor == 0 && mCursor == count - 1)) || (mCursor == 0 && mExtrasFadeOldCursor == count - 1))
			return mExtrasFadeMove / mvs;
		return -(mExtrasFadeMove / mvs);
	}

	inline std::vector<int> visible(float mExtrasCamOffset, int cursor, int fading, int count)
	{
		std::vector<int> updated;
		if (count == 0)
			return updated;

		auto wrap = [count](int index)
		{
			index %= count;
			return index < 0 ? index + count : index;
		};
		const int first = wrap((int)mExtrasCamOffset);
		const int last = wrap((int)(mExtrasCamOffset + 0.99999f));
		updated.push_back(first);
		if (last != first)
			updated.push_back(last);
		if (cursor >= 0 && cursor < count && cursor != first && cursor != last)
			updated.push_back(cursor);
		if (fading >= 0 && fading < count && fading != first && fading != last && fading != cursor)
			updated.push_back(fading);
		return updated;
	}

	inline std::vector<std::pair<int, bool>> neighbours(int cursor, int count)
	{
		std::vector<std::pair<int, bool>> result;
		int distances[] = { -2, 2, -1, 1, 0 };
		for (int dx = 0; dx < 5; dx++)
		{
			int i = cursor + distances[dx];
			int index = i % count;
			if (index < 0)
				index += count;
			result.emplace_back(index, abs(distances[dx]) <= 1);
		}
		return result;
	}

	inline void moveCursorInRange(int& value, int count, int sz)
	{
		if (count >= sz)
			return;

		value += count;
		if (value < 0)
			value += sz;
		if (value >= sz)
			value -= sz;
	}

	inline int toGroup(const std::vector<std::string>& groups, int mCursor, bool forward)
	{
		const int size = (int)groups.size();
		int cursor = mCursor;
		std::string man = groups[cursor];
		int direction = forward ? 1 : -1;

		moveCursorInRange(cursor, direction, size);
		while (cursor != mCursor && groups[cursor] == man)
			moveCursorInRange(cursor, direction, size);

		if (!forward && cursor != mCursor)
		{
			// Find first item
			man = groups[cursor];
			while (cursor != mCursor && groups[cursor] == man)
				moveCursorInRange(cursor, -1, size);

			moveCursorInRange(cursor, 1, size);
		}
		return cursor;
	}
}   // namespace OldSystemView

#endif   // ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_VIEW_H
