#pragma once

// ImageComponent before Rust, with the drawing written down: what ImageComponentRender.cpp and
// ImageComponentProperties.cpp did. The size and the corners are those of OldImage.h. Only for the tests.

#include "math/Transform4x4f.h"

#include "OldImage.h"
#include "WidgetRecorder.h"

namespace OldPicture
{
	struct Picture : OldImage::Image
	{
		bool mVisible = true;
		float mRotation = 0.0f;
		bool mCheckClipping = true;
		bool mAllowFading = true;
		bool mForceLoad = false;
		bool mCustomShaderEnabled = true;
		bool mReflectOnBorders = false;
		bool mHasStencil = false;
		float mSaturation = 1.0f;
		Vector2f mReflection;
		int mHorizontal = 0;
		int mVertical = 0;

		void setColorShift(unsigned int color)
		{
			mColorShift = color;
			mColorShiftEnd = color;
			updateColors();
		}

		void setColorProperty(unsigned int color)
		{
			if (mColorShift == mColorShiftEnd)
				setColorShift(color);
			else
			{
				mColorShift = color;
				updateColors();
			}
		}

		void updateStencil(bool isInShader)
		{
			mHasStencil = mRoundCorners > 0 && !isInShader;
			if (mHasStencil)
				updateRoundCorners();
		}

		void fadeIn(bool textureLoaded)
		{
			if (!mAllowFading || mForceLoad)
				return;

			if (!textureLoaded)
			{
				if (!mFading)
				{
					mFadeOpacity = 0;
					mFading = true;
					updateColors();
				}
			}
			else if (mFading)
			{
				int opacity = mFadeOpacity + 255 / 10;
				if (opacity >= 255)
				{
					mFadeOpacity = 255;
					mFading = false;
				}
				else
					mFadeOpacity = (unsigned char)opacity;

				updateColors();
			}
		}

		Drawing picture() const
		{
			Drawing result = { 'i', { mSaturation }, { mHasStencil, mCustomShaderEnabled } };
			if (mHasStencil)
			{
				result.numbers.push_back(0.0f);
				result.numbers.insert(result.numbers.end(), mRound, mRound + 5);
			}
			else
				result.numbers.push_back(mRoundCorners < 1 ? Math::max(mSize.x(), mSize.y()) * mRoundCorners : mRoundCorners);

			for (const auto& vertex : mVertices)
				add(result, vertex.pos, vertex.tex, vertex.col);
			return result;
		}

		static void add(Drawing& drawing, const Vector2f& pos, const Vector2f& tex, unsigned int color)
		{
			drawing.numbers.insert(drawing.numbers.end(), { pos.x(), pos.y(), tex.x(), tex.y() });
			drawing.colors.push_back(color);
		}

		Drawing reflection() const
		{
			float baseOpacity = (mOpacity * (mFading ? mFadeOpacity / 255.0 : 1.0)) / 255.0;
			float alpha = baseOpacity * ((mColorShift & 0x000000ffu)) / 255.0;
			float alpha2 = baseOpacity * alpha * mReflection.y();
			alpha *= mReflection.x();
			const unsigned int colorT = (mColorShift & 0xffffff00) + (unsigned char)(255.0 * alpha);
			const unsigned int colorB = (mColorShift & 0xffffff00) + (unsigned char)(255.0 * alpha2);

			int h = mVertices[1].pos.y() - mVertices[0].pos.y();
			if (mReflectOnBorders)
				h = mTargetSize.y();

			Drawing result = { 'v', {}, {} };
			add(result, { mVertices[0].pos.x(), mVertices[0].pos.y() + h }, { mVertices[0].tex.x(), mVertices[1].tex.y() }, colorT);
			add(result, { mVertices[1].pos.x(), mVertices[1].pos.y() + h }, { mVertices[1].tex.x(), mVertices[0].tex.y() }, colorB);
			add(result, { mVertices[2].pos.x(), mVertices[2].pos.y() + h }, { mVertices[2].tex.x(), mVertices[3].tex.y() }, colorT);
			add(result, { mVertices[3].pos.x(), mVertices[3].pos.y() + h }, { mVertices[3].tex.x(), mVertices[2].tex.y() }, colorB);
			return result;
		}

		void align(Transform4x4f& trans) const
		{
			Vector2f targetSizePos = (mTargetSize - mSize) * mOrigin * -1;
			if (mVertical < 0)
				trans.translate(0.0f, targetSizePos.y());
			else if (mVertical > 0)
				trans.translate(targetSizePos.x(), targetSizePos.y() + mTargetSize.y() - mSize.y());

			if (mHorizontal < 0)
				trans.translate(targetSizePos.x(), 0.0f);
			else if (mHorizontal > 0)
				trans.translate(targetSizePos.x() + mTargetSize.x() - mSize.x(), targetSizePos.y());
		}

		std::vector<Drawing> render(Transform4x4f trans, const WidgetRecorder& screen)
		{
			if (!mVisible)
				return {};

			if (mCheckClipping && mRotation == 0 && trans.r0().y() == 0 && !screen.isOnScreen)
				return {};

			const auto at = [&trans](char kind)
			{ return Drawing{ kind, { trans.r3().x(), trans.r3().y() }, {} }; };

			if (mColorShift == 0)
				return { at('c') };

			std::vector<Drawing> result = { at('a') };
			result.back().numbers.insert(result.back().numbers.end(), { 0.0f, 0.0f, mSize.x(), mSize.y() });
			if (!mTexture || mOpacity == 0)
			{
				result.push_back(at('c'));
				return result;
			}

			const Vector2f targetSizePos = (mTargetSize - mSize) * mOrigin * -1;
			result.push_back(at('t'));
			result.back().numbers.insert(result.back().numbers.end(), { targetSizePos.x(), targetSizePos.y(), mTargetSize.x(), mTargetSize.y() });
			if (!screen.hasTexture)
			{
				fadeIn(false);
				return result;
			}

			result.push_back({ '(', {}, {} });
			align(trans);
			result.push_back(at('m'));
			fadeIn(true);
			result.push_back(picture());
			if (mReflection.x() != 0 || mReflection.y() != 0)
				result.push_back(reflection());
			result.push_back(at('c'));
			result.push_back({ ')', {}, {} });
			return result;
		}
	};
}   // namespace OldPicture
