#pragma once

// RatingComponent before Rust, with the drawing written down. Only for the tests.

#include "OldWidgets.h"

#include "WidgetRecorder.h"

namespace OldRating
{
	struct Rating
	{
		float mValue = 0.5f;
		unsigned int mColorShift = 0xFFFFFFFF;
		unsigned int mUnfilledColor = 0xFFFFFFFF;
		bool isRight = false;
		unsigned char mOpacity = 255;
		Vector2f mSize = Vector2f(64 * OldWidgets::NUM_RATING_STARS, 64);
		Vector4f mPadding = Vector4f::Zero();

		std::vector<Drawing> render(const Vector2f& parent, bool isOnScreen) const
		{
			if (!isOnScreen)
				return {};

			OldWidgets::Vertex vertices[8];
			OldWidgets::buildRating(mSize, mPadding, mValue, isRight, vertices);

			std::vector<Drawing> drawings;
			drawings.push_back({ 'm', { parent.x(), parent.y() }, {} });
			drawings.push_back({ 'a', { parent.x(), parent.y(), 0.0f, 0.0f, mSize.x(), mSize.y() }, {} });
			for (const int first : { 4, 0 })
			{
				Drawing strip = { 'v', {}, {} };
				for (int i = first; i < first + 4; ++i)
				{
					strip.numbers.insert(strip.numbers.end(), { vertices[i].pos.x(), vertices[i].pos.y(), vertices[i].tex.x(), vertices[i].tex.y() });
					strip.colors.push_back(OldWidgets::fade(first == 0 ? mColorShift : mUnfilledColor, mOpacity));
				}
				drawings.push_back(std::move(strip));
			}
			drawings.push_back({ 'c', { parent.x(), parent.y() }, {} });
			return drawings;
		}
	};
}   // namespace OldRating
