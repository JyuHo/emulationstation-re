#pragma once

// TextComponent before Rust, with the drawing written down: what TextComponentUpdate.cpp and TextComponentRender.cpp
// did. What was already in Rust is used here too. Only for the tests.

#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "math/Vector4f.h"

#include "WidgetRecorder.h"

#include "es_rust.h"

#include <cmath>
#include <string>

namespace OldLabel
{
	enum AutoScrollType : unsigned int
	{
		NONE = 0,
		HORIZONTAL = 1,
		VERTICAL = 2
	};
	enum MultiLineType : unsigned int
	{
		AUTO = 0,
		MULTILINE = 1,
		SINGLELINE = 2
	};

	struct Label
	{
		std::string mText = "text";
		float mLineHeight = 0;
		float mAlphabetWidth = 0;
		float mWidth = 0;    // of the text
		float mHeight = 0;   // once it is cut in lines

		unsigned int mColor = 0x000000FF;
		unsigned int mBgColor = 0;
		bool mRenderBackground = false;
		int mHorizontal = -1;
		int mVertical = 0;
		Vector2f mReflection;
		bool mReflectOnBorders = false;
		int mMarqueeOffset = 0;
		int mMarqueeOffset2 = 0;
		int mMarqueeTime = 0;
		int mTextLength = -1;
		int mAutoScrollDelay = 6000;
		int mAutoScrollSpeed = 150;
		AutoScrollType mAutoScroll = NONE;
		MultiLineType mMultiline = AUTO;

		bool mShowing = false;
		bool mVisible = true;
		bool mIsExtra = false;
		float mRotation = 0;
		unsigned char mOpacity = 255;
		Vector2f mSize;
		Vector4f mPadding;

		void resetTime()
		{
			if (mAutoScroll != NONE && !mText.empty())
				mMarqueeTime = -mAutoScrollDelay + mAutoScrollSpeed;
			else
				mMarqueeTime = 0;
		}

		void restart()
		{
			mMarqueeOffset = 0;
			mMarqueeOffset2 = 0;
			resetTime();
		}

		void update(int deltaTime)
		{
			if (!mShowing)
			{
				mMarqueeTime = 0;
				mMarqueeOffset = 0;
				mMarqueeOffset2 = 0;
				return;
			}

			int sy = mSize.y() - mPadding.y() - mPadding.w();

			const bool isMultiline = es_text_has_lines(mMultiline, mAutoScroll == HORIZONTAL, mSize.y(), sy, mLineHeight);
			EsMoving moving = { mMarqueeOffset, mMarqueeOffset2, mMarqueeTime };

			if (mAutoScroll == HORIZONTAL && !isMultiline && mSize.x() > 0)
			{
				if (mTextLength < 0)
					mTextLength = mWidth;

				const EsMovingLine line = { static_cast<float>(mTextLength), mSize.x() - mPadding.x() - mPadding.z(), mAlphabetWidth, 1000.0f };
				es_moving_go_around(&moving, deltaTime, &line);
			}
			else if (mAutoScroll == VERTICAL && mSize.y() > 0)
			{
				if (mTextLength < 0)
					mTextLength = mHeight;

				const int room = mSize.y() - mPadding.y() - mPadding.y();
				es_moving_go_down(&moving, deltaTime, mTextLength, room, mAutoScrollDelay, mAutoScrollSpeed);
			}
			else
				moving = {};

			mMarqueeOffset = moving.offset;
			mMarqueeOffset2 = moving.second;
			mMarqueeTime = moving.time;
		}

		static Drawing matrix(char kind, Transform4x4f& trans)
		{
			const float* numbers = &trans.r0().x();
			if (kind == 'x')
				return { 'x', { numbers, numbers + 16 }, {} };
			return { kind, { trans.r3().x(), trans.r3().y() }, {} };
		}

		static Drawing outline(char kind, Transform4x4f& trans, float x, const Vector2f& size)
		{
			Drawing result = matrix(kind, trans);
			result.numbers.insert(result.numbers.end(), { x, 0.0f, size.x(), size.y() });
			return result;
		}

		std::vector<Drawing> render(Transform4x4f trans, const WidgetRecorder& screen)
		{
			if (!mVisible || (mColor & 0xFFu) == 0)
				return {};

			EsRect rect = es_rect_of_component(&trans.r0().x(), mSize.x(), mSize.y());
			if (mRotation == 0 && trans.r0().y() == 0 && !screen.isOnScreen)
				return {};

			std::vector<Drawing> result;
			if (mRenderBackground && mBgColor != 0)
			{
				result.push_back(matrix('m', trans));
				result.push_back({ 'r', { 0.0f, 0.0f, mSize.x(), mSize.y() }, { es_color_fade_text(mBgColor, mOpacity) } });
			}

			if (!screen.hasText)
			{
				result.push_back(matrix('c', trans));
				return result;
			}

			std::vector<float> shader;
			bool popClipRect = false;

			if (mRotation == 0 && trans.r0().y() == 0)
			{
				if (mIsExtra && mVertical == -1 && mMultiline == MULTILINE && mAutoScroll == NONE)
				{
					rect.height = es_text_whole_lines(rect.height, screen.text[2]);
					popClipRect = true;
				}
				else if (mAutoScroll != NONE || mIsExtra)
				{
					if (mAutoScroll == VERTICAL)
						shader = { (float)mMarqueeOffset, (float)rect.height };

					popClipRect = true;
				}
			}
			if (popClipRect)
				result.push_back({ '[', { (float)rect.x, (float)rect.y, (float)rect.width, (float)rect.height }, {} });

			result.push_back({ '(', {}, {} });

			const Vector2f textSize(screen.text[0], screen.text[1]);
			float yOff = 0;
			if (mVertical == 1)
				yOff = (mSize.y() - textSize.y() - mPadding.w());
			else if (mVertical == 0)
				yOff = (mSize.y() - textSize.y()) / 2.0f;

			Vector3f off(mPadding.x(), mPadding.y() + yOff, 0);
			result.push_back(outline('a', trans, 0.0f, mSize));

			Transform4x4f drawTrans = trans;

			if (mMarqueeOffset != 0.0)
			{
				if (mAutoScroll == VERTICAL)
					trans.translate(off - Vector3f(0, (float)mMarqueeOffset, 0));
				else
					trans.translate(off - Vector3f((float)mMarqueeOffset, 0, 0));
			}
			else
				trans.translate(off);

			result.push_back(outline('t', trans, mHorizontal < 0 ? 0.0f : mHorizontal > 0 ? mSize.x() - textSize.x()
			                                                                              : (mSize.x() - textSize.x()) / 2.0f,
			    textSize));
			result.push_back(matrix('x', trans));
			result.back().numbers.insert(result.back().numbers.end(), shader.begin(), shader.end());

			if (mMarqueeOffset2 != 0.0 && mAutoScroll != VERTICAL)
			{
				trans = drawTrans;
				trans.translate(off - Vector3f((float)mMarqueeOffset2, 0, 0));
				result.push_back(matrix('x', trans));
			}

			if (mReflection.x() != 0 || mReflection.y() != 0)
			{
				Transform4x4f mirror = trans;
				mirror.translate(-off);
				mirror.r1().y() = -mirror.r1().y();
				mirror.r3().y() = mirror.r3().y() + off.y() + textSize.y();

				if (mReflectOnBorders)
					mirror.r3().y() = mirror.r3().y() + mSize.y();
				else
					mirror.r3().y() = mirror.r3().y() + textSize.y();
				result.push_back(matrix('m', mirror));

				uint32_t colors[2];
				es_image_reflection(mColor, es_image_opacity(mOpacity, 255), &mReflection.x(), colors);
				const float* numbers = &mirror.r0().x();
				result.push_back({ 'y', { numbers, numbers + 16 }, { colors[0], colors[1] } });
			}

			result.push_back(matrix('c', drawTrans));
			result.push_back({ ')', {}, {} });
			if (popClipRect)
				result.push_back({ ']', {}, {} });
			return result;
		}
	};
}   // namespace OldLabel
