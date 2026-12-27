#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_CONTROLS_H
#define ES_RUST_TESTS_REFERENCE_OLD_CONTROLS_H

// The rules of SliderComponent, SwitchComponent and StackPanelComponent before Rust. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"

#include <sstream>
#include <string>
#include <vector>

namespace OldControls
{
	inline int calculatePrecision(float step)
	{
		std::string stepStr = std::to_string(step);
		size_t decimalPointPos = stepStr.find('.');
		if (decimalPointPos == std::string::npos)
			return 0;
		stepStr.erase(stepStr.find_last_not_of('0') + 1, std::string::npos);
		return stepStr.length() - decimalPointPos - 1;
	}

	struct Slider
	{
		float mMin, mMax, mSingleIncrement, mValue;
		bool mIsAutoMode;

		bool getAuto() const
		{
			return mValue == (mMin - mSingleIncrement);
		}

		void setValue(float value)
		{
			if (mValue == value)
				return;

			if (mIsAutoMode && value == (mMin - mSingleIncrement))
				mValue = mMin - mSingleIncrement;
			else
			{
				if (value < mMin)
					mValue = mMin;
				else if (value > mMax)
					mValue = mMax;
				else
					mValue = value;
			}
		}

		void left()
		{
			if (mIsAutoMode && getAuto())
				return;
			if (mIsAutoMode && mValue <= mMin)
				mValue = mMin - mSingleIncrement;
			else
				setValue(mValue - mSingleIncrement);
		}

		void right()
		{
			if (mIsAutoMode && getAuto())
				setValue(mMin);
			else
				setValue(mValue + mSingleIncrement);
		}

		void repeat(float mMoveRate)
		{
			float newValue = mValue + mMoveRate;
			if (newValue < mMin)
				newValue = mMin;
			else if (newValue > mMax)
				newValue = mMax;
			setValue(newValue);
		}

		void drag(int pos, float lineLength)
		{
			if (pos < 0)
				pos = 0;
			else if (pos >= lineLength)
				pos = lineLength;

			float value = (float)pos / lineLength;
			value = mMin + (value)*mMax;
			if (mIsAutoMode && pos == 0)
				mValue = mMin - mSingleIncrement;
			else
				setValue(value);
		}

		std::string text(float value, const std::string& mSuffix) const
		{
			std::stringstream ss;
			int precision = calculatePrecision(mSingleIncrement);
			ss << std::fixed;
			if (mSingleIncrement < 1)
				ss.precision(precision);
			else
				ss.precision(0);
			ss << value;
			ss << mSuffix;
			return ss.str();
		}

		float place(float lineLength) const
		{
			return ((mValue - mMin) / (mMax - mMin)) * lineLength;
		}
	};

	struct Switch
	{
		bool mState, mHasAuto, mAutoState;

		bool press(int button)
		{
			if (button == 0)
			{
				if (mHasAuto)
				{
					if (mAutoState)
					{
						mAutoState = false;
						mState = true;
					}
					else if (mState)
						mState = false;
					else
						mAutoState = true;
				}
				else
					mState = !mState;
				return true;
			}

			if (button == 1 && (mState || (mHasAuto && mAutoState)))
			{
				if (mHasAuto && !mAutoState)
					mAutoState = true;
				else
				{
					mAutoState = false;
					mState = false;
				}
				return true;
			}

			if (button == 2 && (!mState || (mHasAuto && mAutoState)))
			{
				if (mHasAuto && !mAutoState)
					mAutoState = true;
				else
				{
					mAutoState = false;
					mState = true;
				}
				return true;
			}

			return false;
		}
	};

	// A component of the test: a text takes at most its own width, and a picture keeps its shape
	struct Child
	{
		enum Kind
		{
			OTHER,
			TEXT,
			PICTURE
		} kind;
		Vector2f size, origin, position;
		float textWidth;

		void setSize(const Vector2f& to)
		{
			size = kind == TEXT && to.x() == 0 ? Vector2f(textWidth, to.y()) : to;
		}
		void setMaxSize(float w, float h)
		{
			const float scale = size.x() * h > size.y() * w ? w / size.x() : h / size.y();
			size = size * scale;
		}
	};

	inline void performLayout(std::vector<Child>& mChildren, const Vector2f& mSize, float mSeparator, bool mHorizontal, bool mReverse)
	{
		int pos = 0;
		if (mReverse)
			pos = mHorizontal ? mSize.x() : mSize.y();

		bool aligned = false;
		for (auto& item : mChildren)
		{
			Child* child = &item;
			const bool maxSize = child->kind == Child::PICTURE;
			const bool text = child->kind == Child::TEXT;
			if (mHorizontal)
			{
				float sz = child->size.x();
				bool wasAligned = aligned;
				if (!wasAligned)
				{
					if (mReverse && pos - sz < 0)
					{
						wasAligned = true;
						sz = Math::max(0.0f, (float)pos);
					}
					else if (!mReverse && pos + sz >= mSize.x())
					{
						wasAligned = true;
						sz = Math::max(0.0f, mSize.x() - pos);
					}
				}

				if (maxSize)
					child->setMaxSize(child->size.x(), mSize.y());
				else if (text)
				{
					child->setSize(Vector2f(0, mSize.y()));
					child->setSize(Vector2f(Math::min(sz, child->size.x()), mSize.y()));
					if (wasAligned && child->size.x() < sz)
						wasAligned = false;
				}
				else if (child->size != Vector2f(sz, mSize.y()))
					child->setSize(Vector2f(sz, mSize.y()));

				aligned |= wasAligned;

				const float across = maxSize ? child->position.y() - child->size.y() * child->origin.y() + mSize.y() * child->origin.y() : child->position.y();
				if (mReverse)
				{
					auto childpos = pos - child->size.x() + child->size.x() * child->origin.x();
					child->position = Vector2f(childpos, across);
					if (child->size.x() > 0)
						pos -= child->size.x() + mSeparator;
				}
				else
				{
					auto childpos = pos + child->size.x() * child->origin.x();
					child->position = Vector2f(childpos, across);
					if (child->size.x() > 0)
						pos += child->size.x() + mSeparator;
				}
			}
			else
			{
				if (maxSize)
					child->setMaxSize(mSize.x(), child->size.y());
				else if (child->size != Vector2f(mSize.x(), child->size.y()))
					child->setSize(Vector2f(mSize.x(), child->size.y()));

				// C++ used the height of the panel for the pictures of a reversed column: it is right here
				const float across = maxSize ? child->position.x() - child->size.x() * child->origin.x() + mSize.x() * child->origin.x() : child->position.x();
				if (mReverse)
				{
					auto childpos = pos - child->size.y() + child->size.y() * child->origin.y();
					child->position = Vector2f(across, childpos);
					if (child->size.y() > 0)
						pos -= child->size.y() + mSeparator;
				}
				else
				{
					auto childpos = pos + child->size.y() * child->origin.y();
					child->position = Vector2f(across, childpos);
					if (child->size.y() > 0)
						pos += child->size.y() + mSeparator;
				}
			}
		}
	}
}   // namespace OldControls

#endif   // ES_RUST_TESTS_REFERENCE_OLD_CONTROLS_H
