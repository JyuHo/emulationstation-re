#pragma once

// RectangleComponent before Rust, with the drawing written down. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"

#include "WidgetRecorder.h"

#include <cstdio>
#include <map>
#include <string>

namespace OldRectangle
{
	inline std::string toHexString(unsigned int color)
	{
		char hex[10];
		snprintf(hex, sizeof(hex), "%08X", color);
		return hex;
	}

	struct Rectangle
	{
		unsigned int mColor = 0;
		unsigned int mColorEnd = 0;
		unsigned int mBorderColor = 0;
		unsigned int mInnerShadowColor = 0;
		unsigned int mOuterShadowColor = 0;
		float mBorderSize = 1.0f;
		float mRoundCorners = 0.0f;
		float mInnerShadowSize = 0.0f;
		float mOuterShadowSize = 0.0f;
		bool mGradient = false;
		bool mGradientHorizontal = false;

		bool mVisible = true;
		float mRotation = 0.0f;
		Vector2f mPosition;
		Vector2f mSize;

		std::map<std::string, std::string> parameters() const
		{
			return {
				{ "borderSize", std::to_string(mBorderSize) },
				{ "borderColor", toHexString(mBorderColor) },
				{ "cornerRadius", std::to_string(mRoundCorners) },
				{ "innerShadowSize", std::to_string(mInnerShadowSize) },
				{ "innerShadowColor", toHexString(mInnerShadowColor) },
				{ "outerShadowSize", std::to_string(mOuterShadowSize) },
				{ "outerShadowColor", toHexString(mOuterShadowColor) },
				{ "bilinearFiltering", "false" }
			};
		}

		// isStraight: neither the rectangle nor its parent is turned
		std::vector<Drawing> render(const Vector2f& parent, bool isStraight, const WidgetRecorder& screen) const
		{
			if (!mVisible)
				return {};

			if (isStraight && !screen.isOnScreen)
				return {};

			const Drawing trans = { 'm', { parent.x() + mPosition.x(), parent.y() + mPosition.y() }, {} };
			const Drawing children = { 'c', trans.numbers, {} };
			std::vector<Drawing> result = { trans };

			const bool hasFill = (mColor & 0xFFu) != 0u;
			const bool hasBorder = mBorderSize > 0.0f && (mBorderColor & 0xFFu) != 0u;
			const bool useShader = screen.hasShaders &&
			    (mRoundCorners != 0.0f || mInnerShadowSize > 0.0f || mOuterShadowSize > 0.0f ||
			        mGradient || hasBorder);

			if (!hasFill && !hasBorder)
			{
				result.push_back(children);
				return result;
			}

			if (useShader)
			{
				if (screen.hasTexture)
				{
					const float outerPx = mOuterShadowSize < 1.0f ? mSize.y() * mOuterShadowSize : mOuterShadowSize;
					const float borderPx = mBorderSize < 1.0f ? mSize.y() * mBorderSize : mBorderSize;
					const float expand = Math::max(0.0f, outerPx + (mBorderSize > 0.0f ? borderPx : 0.0f));

					const unsigned int topColor = mColor;
					const unsigned int bottomColor = mGradient ? mColorEnd : mColor;

					Drawing strip = { 's',
						{ -expand, -expand, 0.0f, 0.0f,
						    -expand, mSize.y() + expand, 0.0f, 1.0f,
						    mSize.x() + expand, -expand, 1.0f, 0.0f,
						    mSize.x() + expand, mSize.y() + expand, 1.0f, 1.0f },
						{ topColor, bottomColor, topColor, bottomColor } };
					if (mGradient && mGradientHorizontal)
						strip.colors = { topColor, topColor, bottomColor, bottomColor };
					result.push_back(strip);
				}

				result.push_back(children);
				return result;
			}

			float borderPadding = mRoundCorners != 0.0f ? (mBorderSize + 1.0f) / 2.0f : 0.0f;
			const std::vector<float> area = { borderPadding, borderPadding, mSize.x() - 2.0f * borderPadding, mSize.y() - 2.0f * borderPadding, mBorderSize, mRoundCorners };

			if (mColor != 0)
			{
				result.push_back(trans);
				result.push_back({ 'b', area, { mColor, 0 } });
			}

			result.push_back(children);

			if (mBorderSize != 0 && mBorderColor != 0)
			{
				result.push_back(trans);
				result.push_back({ 'b', area, { 0, mBorderColor } });
			}
			return result;
		}
	};
}   // namespace OldRectangle
