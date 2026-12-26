#pragma once

// NinePatchComponent before Rust, with the drawing written down: what NinePatchComponentGeometry.cpp and
// NinePatchComponentRender.cpp did. Only for the tests.

#include "math/Vector3f.h"

#include "OldWidgets.h"
#include "WidgetRecorder.h"

#include "es_rust.h"

namespace OldFrame
{
	struct Frame
	{
		unsigned int mEdgeColor;
		unsigned int mCenterColor;
		unsigned int mAnimateColor = 0xFFFFFFFF;
		float mAnimateTiming = 0;
		float mTimer = 0;
		Vector2f mCornerSize = Vector2f(16, 16);
		Vector2f mTexture;
		bool mHasTexture = false;
		bool mIsDefaultPicture = false;

		bool mVisible = true;
		float mRotation = 0.0f;
		unsigned char mOpacity = 255;
		Vector2f mOrigin;
		Vector2f mPosition;
		Vector2f mSize;
		Vector4f mPadding;

		void update(int deltaTime)
		{
			if (mAnimateTiming > 0)
			{
				mTimer += deltaTime;
				if (mTimer >= 2 * mAnimateTiming)
					mTimer = 0;
			}
		}

		void fitTo(Vector2f size, Vector3f position, Vector2f padding)
		{
			size += padding;
			position[0] -= padding.x() / 2;
			position[1] -= padding.y() / 2;

			mSize = size + mCornerSize * 2;
			mPosition = Vector2f(position.x() + Math::lerp(-mCornerSize.x(), mCornerSize.x(), mOrigin.x()),
			    position.y() + Math::lerp(-mCornerSize.y(), mCornerSize.y(), mOrigin.y()));
		}

		unsigned int getShownColor(unsigned int color) const
		{
			if (mAnimateTiming > 0)
				color = es_color_mix(color, mAnimateColor, OldWidgets::pulse(mTimer, mAnimateTiming));

			return OldWidgets::fade(color, mOpacity);
		}

		Drawing strip() const
		{
			OldWidgets::Vertex corners[36];
			OldWidgets::buildFrame(mSize, mCornerSize, mPadding, mTexture, corners);

			// C++ took the margin at the top for the column of the middle, and the left one for the first row
			if (mPadding.x() != mPadding.y())
			{
				for (int i = 0; i < 36; ++i)
				{
					if (i / 4 % 3 == 1)
						corners[i].pos.x() = mPadding.x() + mCornerSize.x() + (i % 4 >= 2 ? mSize.x() - mCornerSize.x() * 2 - mPadding.x() - mPadding.z() : 0.0f);
					if (i / 12 == 0)
						corners[i].pos.y() = mPadding.y() + (i % 2 == 1 ? mCornerSize.y() : 0.0f);
				}
			}

			Drawing result = { 'v', {}, {} };
			for (int part = 0; part < 9; ++part)
			{
				for (int i : { 0, 0, 1, 2, 3, 3 })
				{
					const OldWidgets::Vertex& corner = corners[part * 4 + i];
					result.numbers.insert(result.numbers.end(), { corner.pos.x(), corner.pos.y(), corner.tex.x(), corner.tex.y() });
					result.colors.push_back(getShownColor(part == 4 ? mCenterColor : mEdgeColor));
				}
			}
			return result;
		}

		std::vector<Drawing> render(const Vector2f& parent, const WidgetRecorder& screen) const
		{
			if (!mVisible || !mHasTexture)
				return {};

			if (mRotation == 0 && !screen.isOnScreen)
				return {};

			const std::vector<float> trans = { parent.x() + mPosition.x() - mOrigin.x() * mSize.x(), parent.y() + mPosition.y() - mOrigin.y() * mSize.y() };
			std::vector<Drawing> result = { { 'p', trans, {} } };

			if (mCornerSize.x() <= 1 && mCornerSize.y() <= 1 && mCornerSize.x() == mCornerSize.y() && mIsDefaultPicture)
			{
				const unsigned int edgeColor = getShownColor(mEdgeColor);
				result.push_back({ 'm', trans, {} });
				if (mCornerSize.x() > 0)
				{
					int radius = Math::max(mSize.x(), mSize.y()) * mCornerSize.x();
					result.push_back({ 'o', { 0, 0, mSize.x(), mSize.y(), (float)radius }, { edgeColor } });
				}
				else
					result.push_back({ 'r', { 0, 0, mSize.x(), mSize.y() }, { edgeColor } });
			}
			else if (screen.hasTexture)
			{
				result.push_back({ 'm', trans, {} });
				result.push_back(strip());
			}

			result.push_back({ 'c', trans, {} });
			return result;
		}
	};
}   // namespace OldFrame
