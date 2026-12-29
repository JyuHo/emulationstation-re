#pragma once

// What ScrollableContainer did before its logic was written in Rust, for the parity test.

#include <vector>

namespace OldScrollable
{
	constexpr int AUTO_SCROLL_RESET_DELAY = 6000;   // ms to reset to top after we reach the bottom
	constexpr int AUTO_SCROLL_DELAY = 6000;         // ms to wait before we start to scroll
	constexpr int AUTO_SCROLL_SPEED = 150;          // ms between scrolls

	struct Child
	{
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
	};

	inline void contentSize(const std::vector<Child>& children, float& maxX, float& maxY)
	{
		maxX = 0.0f;
		maxY = 0.0f;
		for (const Child& child : children)
		{
			const float bottomRightX = child.width + child.x;
			const float bottomRightY = child.height + child.y;
			if (bottomRightX > maxX)
				maxX = bottomRightX;
			if (bottomRightY > maxY)
				maxY = bottomRightY;
		}
	}

	struct Scrollable
	{
		float scrollX = 0.0f;
		float scrollY = 0.0f;
		float dirX = 0.0f;
		float dirY = 0.0f;
		int autoScrollDelay = 0;
		int autoScrollSpeed = 0;
		int autoScrollAccumulator = 0;
		bool atEnd = false;
		int autoScrollResetAccumulator = 0;

		void setAutoScroll(bool autoScroll)
		{
			if (autoScroll)
			{
				dirX = 0.0f;
				dirY = 1.0f;
				autoScrollDelay = AUTO_SCROLL_DELAY;
				autoScrollSpeed = AUTO_SCROLL_SPEED;
				reset();
			}
			else
			{
				dirX = 0.0f;
				dirY = 0.0f;
				autoScrollDelay = 0;
				autoScrollSpeed = 0;
				autoScrollAccumulator = 0;
			}
		}

		void reset()
		{
			scrollX = 0.0f;
			scrollY = 0.0f;
			autoScrollResetAccumulator = 0;
			autoScrollAccumulator = -autoScrollDelay + autoScrollSpeed;
			atEnd = false;
		}

		void update(int deltaTime, float viewWidth, float viewHeight, const std::vector<Child>& children)
		{
			if (autoScrollSpeed != 0)
			{
				autoScrollAccumulator += deltaTime;
				while (autoScrollAccumulator >= autoScrollSpeed)
				{
					scrollX += dirX;
					scrollY += dirY;
					autoScrollAccumulator -= autoScrollSpeed;
				}
			}

			if (scrollX < 0.0f)
				scrollX = 0.0f;
			if (scrollY < 0.0f)
				scrollY = 0.0f;

			float contentWidth = 0.0f;
			float contentHeight = 0.0f;
			contentSize(children, contentWidth, contentHeight);

			if (scrollX + viewWidth > contentWidth)
			{
				scrollX = contentWidth - viewWidth;
				atEnd = true;
			}
			if (contentHeight < viewHeight)
				scrollY = 0.0f;
			else if (scrollY + viewHeight > contentHeight)
			{
				scrollY = contentHeight - viewHeight;
				atEnd = true;
			}

			if (atEnd)
			{
				autoScrollResetAccumulator += deltaTime;
				if (autoScrollResetAccumulator >= AUTO_SCROLL_RESET_DELAY)
					reset();
			}
		}
	};
}   // namespace OldScrollable
