#pragma once

// render and renderExtras of SystemView before the Rust port, for system_extras_parity_tests.cpp. What they drew is
// written in a list.

#include "es_rust_systems.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "reference/OldSystemView.h"

#include <algorithm>
#include <climits>
#include <string>
#include <unordered_set>
#include <vector>

namespace OldSystemExtras
{
	enum class Show
	{
		No,
		Yes,
		Fade,
		FadeAndMove
	};

	struct Extra
	{
		std::string value;
		EsExtraKind kind;
		float zIndex;
		bool isOut;
		bool isStatic;
		bool isBackground;
		bool isWall;
	};

	using Extras = std::vector<Extra>;
	using Shows = std::vector<Show>;
	using Values = std::unordered_set<std::string>;

	// The two sets of paths and values of renderExtras(), then what it did with each extra
	inline void showBefore(const Extras& old, const Extras& cursor, Shows& showOld, Shows& showCursor)
	{
		Values paths;
		Values values;
		for (const Extra& extra : cursor)
		{
			if (extra.isOut || extra.isStatic)
				continue;
			if (extra.kind == EsExtraKind::Picture)
				paths.insert(extra.value);
			else if (extra.kind == EsExtraKind::Text)
				values.insert(extra.value);
		}
		const Values allPaths = paths;
		const Values allValues = values;
		for (const Extra& extra : old)
		{
			if (extra.isOut || extra.isStatic)
				continue;
			if (extra.kind == EsExtraKind::Picture)
				paths.erase(extra.value);
			else if (extra.kind == EsExtraKind::Text)
				values.erase(extra.value);
		}

		for (const Extra& extra : old)
		{
			Show show = Show::No;
			if (extra.isOut || extra.isStatic)
				show = Show::No;
			else if (extra.kind == EsExtraKind::Picture)
			{
				if (allPaths.find(extra.value) == allPaths.cend())
					show = extra.isBackground ? Show::Yes : Show::Fade;
				else if (extra.isWall)
					show = Show::Yes;
			}
			else if (extra.kind == EsExtraKind::Text && allValues.find(extra.value) == allValues.cend())
				show = Show::Fade;
			showOld.push_back(show);
		}

		for (const Extra& extra : cursor)
		{
			Show show = Show::Yes;
			if (extra.isOut)
				show = Show::No;
			else if (!extra.isStatic)
			{
				if (extra.kind == EsExtraKind::Picture)
				{
					if (paths.find(extra.value) != paths.cend())
						show = Show::FadeAndMove;
					else if (extra.isWall)
						show = Show::Fade;
				}
				else if (extra.kind == EsExtraKind::Text && values.find(extra.value) != values.cend())
					show = Show::Fade;
			}
			showCursor.push_back(show);
		}
	}

	inline float round(float number)
	{
		return static_cast<float>(static_cast<int>(number + 0.5));
	}

	struct View
	{
		// The state of SystemView
		std::vector<Extras> mEntries;
		Vector2f mSize;
		int screen[2];
		int mCursor;
		float mExtrasCamOffset;
		float mExtrasFadeOpacity;
		float mExtrasFadeMove;
		int mExtrasFadeOldCursor;
		bool mExtraTransitionHorizontal;
		bool isShowing;
		float carouselZIndex;
		float infoZIndex;

		std::vector<std::string> drawn;

		void render(const Transform4x4f& trans)
		{
			const auto minMax = std::minmax(carouselZIndex, infoZIndex);
			renderExtras(trans, INT16_MIN, minMax.first);
			drawn.emplace_back("backgrounds");
			drawn.emplace_back(carouselZIndex > infoZIndex ? "information" : "carousel");
			renderExtras(trans, minMax.first, minMax.second);
			drawn.emplace_back(carouselZIndex > infoZIndex ? "carousel" : "information");
			renderExtras(trans, minMax.second, INT16_MAX);
		}

		void clip(int x, int y, int w, int h)
		{
			drawn.push_back("clip " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(w) + " " + std::to_string(h));
		}

		void extra(int system, size_t index, const Transform4x4f& trans, float opacity)
		{
			std::string line = "extra " + std::to_string(system) + " " + std::to_string(index) + " " + std::to_string(opacity);
			for (int i = 0; i < 16; ++i)
				line += " " + std::to_string((&trans.r0().x())[i]);
			drawn.push_back(line);
		}

		static bool isVisible(const Transform4x4f& trans, const Vector2f& size, const int* screen)
		{
			const float x = trans.translation().x(), y = trans.translation().y();
			return x < screen[0] && y < screen[1] && x + size.x() > 0 && y + size.y() > 0;
		}

		void renderStatic(int system, size_t index, const Transform4x4f& trans, const Vector3f& translation, const int* area)
		{
			int part[4] = { area[0], area[1], area[2], area[3] };
			bool popClip = false;
			if (translation.x() > screen[0] || translation.y() > screen[1])
				return;
			if (translation.x() < 0)
			{
				const int x = round(area[2] + translation.x());
				if (x == 0)
					return;
				part[0] = 0;
				part[2] = x;
				popClip = true;
				part[1] = round(translation.y());
			}
			else if (translation.y() < 0)
			{
				const int y = round(area[3] + translation.y());
				if (y == 0)
					return;
				part[1] = 0;
				part[3] = y;
				popClip = true;
				part[0] = round(translation.x());
			}
			if (popClip)
				clip(part[0], part[1], part[2], part[3]);
			extra(system, index, trans, 1.0f);
			if (popClip)
				drawn.emplace_back("end");
		}

		void renderExtras(const Transform4x4f& trans, float lower, float upper)
		{
			const int count = (int)mEntries.size();
			for (Extras& entry : mEntries)
				for (Extra& extra : entry)
					extra.isOut = extra.zIndex < lower || extra.zIndex >= upper;

			clip(0, 0, (int)mSize.x(), (int)mSize.y());

			const Extras none;
			const auto isSystem = [count](int system)
			{ return system >= 0 && system < count; };
			const Extras& selected = isSystem(mCursor) ? mEntries[mCursor] : none;
			Shows showOld;
			Shows showCursor;
			if (mExtrasFadeOpacity && isSystem(mExtrasFadeOldCursor) && mExtrasFadeOldCursor != mCursor)
			{
				showBefore(mEntries[mExtrasFadeOldCursor], selected, showOld, showCursor);
				clip((int)trans.translation().x(), (int)trans.translation().y(), (int)mSize.x(), (int)mSize.y());
				for (size_t i = 0; i < showOld.size(); ++i)
					if (showOld[i] != Show::No)
						extra(mExtrasFadeOldCursor, i, trans, showOld[i] == Show::Fade ? mExtrasFadeOpacity : 1.0f);
				drawn.emplace_back("end");
			}
			else if (mExtrasFadeOpacity)
				showBefore(selected, selected, showOld, showCursor);

			for (int i = (int)mExtrasCamOffset; i <= (int)(mExtrasCamOffset + 0.99999f); i++)
			{
				const int index = (i % count + count) % count;
				if (mExtrasFadeOpacity && (index == mExtrasFadeOldCursor || index != mCursor))
					continue;
				if (!isShowing && index != mCursor)
					continue;

				Transform4x4f extrasTrans = trans;
				if (mExtraTransitionHorizontal)
					extrasTrans.translate(Vector3f((i - mExtrasCamOffset) * mSize.x(), 0, 0));
				else
					extrasTrans.translate(Vector3f(0, (i - mExtrasCamOffset) * mSize.y(), 0));
				if (!isVisible(extrasTrans, mSize, screen))
					continue;

				const Vector3f translation = extrasTrans.translation();
				int size[2] = { static_cast<int>(round(mSize.x())), static_cast<int>(round(mSize.y())) };
				const int axis = mExtraTransitionHorizontal ? 0 : 1;
				const float start = axis == 0 ? translation.x() : translation.y();
				const float length = axis == 0 ? mSize.x() : mSize.y();
				if (start >= 0 && start <= screen[axis] && start + length > screen[axis])
					size[axis] = screen[axis] - start;
				const int area[4] = { static_cast<int>(round(translation.x())), static_cast<int>(round(translation.y())), size[0], size[1] };
				clip(area[0], area[1], area[2], area[3]);

				const Extras& extras = mEntries[index];
				for (size_t j = 0; j < extras.size(); ++j)
				{
					if (extras[j].isOut)
						continue;
					const Show show = index == mCursor && !showCursor.empty() ? showCursor[j] : Show::Yes;
					if (extras[j].isStatic)
					{
						renderStatic(index, j, trans, translation, area);
						continue;
					}
					Transform4x4f moved = extrasTrans;
					if (show == Show::FadeAndMove && mExtrasFadeMove)
					{
						const float by = OldSystemView::shift(mExtrasFadeOldCursor, mCursor, count, mExtrasFadeMove);
						moved.translate(mExtraTransitionHorizontal ? Vector3f(by * mSize.x(), 0, 0) : Vector3f(0, by * mSize.y(), 0));
					}
					extra(index, j, moved, show == Show::Yes ? 1.0f : 1.0f - mExtrasFadeOpacity);
				}
				drawn.emplace_back("end");
			}
			drawn.emplace_back("end");
		}
	};
}   // namespace OldSystemExtras
