#pragma once
// The C++ code that es-utils/src/animation.rs replaced: StoryAnimation of StoryboardAnimator.h, and Renderer::mixColors.

#include <cmath>

namespace OldAnimation
{
	enum EasingMode
	{
		Linear,
		EaseIn,
		EaseInCubic,
		EaseInQuint,
		EaseOut,
		EaseOutCubic,
		EaseOutQuint,
		EaseInOut,
		Bump
	};

	struct Animation
	{
		int duration;
		int repeat;
		bool autoReverse;
		EasingMode easingMode;
	};

	struct StoryAnimation
	{
		const Animation* animation;
		float currentValue = 0.0f;
		int _repeatCount = 0;
		int _currentTime = 0;
		bool _isReversed = false;

		bool update(int elapsed)
		{
			if (_isReversed)
				_currentTime -= elapsed;
			else
				_currentTime += elapsed;

			bool ended = false;
			bool pseudoEnd = false;

			if (!_isReversed && _currentTime > animation->duration)
			{
				if (animation->autoReverse)
				{
					_isReversed = true;
					_currentTime = animation->duration;
				}
				else
				{
					pseudoEnd = true;
					_currentTime = 0;
				}
			}
			else if (_isReversed && _currentTime < 0)
			{
				_currentTime = 0;
				_isReversed = false;
				pseudoEnd = true;
			}

			if (pseudoEnd)
			{
				if (animation->repeat == 1)
					ended = true;
				else if (animation->repeat > 1)
				{
					_repeatCount++;
					if (_repeatCount >= animation->repeat)
						ended = true;
					else
						_currentTime = 0;
				}
			}

			if (ended || animation->duration == 0)
			{
				currentValue = static_cast<float>(animation->autoReverse ? 0.0f : 1.0f);
				return false;
			}

			float value = 0;

			if (_currentTime >= animation->duration)
				value = 1;
			else if (_currentTime < animation->duration)
			{
				float b = 0;
				float c = 1;

				float t = _currentTime / (float)animation->duration;
				if (t > 1)
					t = 1;

				switch (animation->easingMode)
				{
				case EaseIn:
					value = (t * t + b);
					break;

				case EaseInCubic:
					value = t * t * t;
					break;

				case EaseInQuint:
					value = t * t * t * t * t;
					break;

				case EaseOut:
					value = (-c * t * (t - 2.0f));
					break;

				case EaseOutCubic:
					t = t - 1.0f;
					value = t * t * t + 1.0f;
					break;

				case EaseOutQuint:
					t = t - 1.0f;
					value = t * t * t * t * t + 1.0f;
					break;

				case EaseInOut:
					t = _currentTime / ((float)animation->duration / 2.0f);
					if (t < 1)
						value = t * t / 2.0f;
					else
					{
						t--;
						value = (-c / 2.0f * (t * (t - 2.0f) - 1.0f));
					}
					break;

				case Bump:
					// It had more decimals, that are not in the result
					value = sin(3.14159265358979323846 * t / 2.0) + sin(3.14159265358979323846 * t) / 2.0;
					break;

				default:
					value = t;
					break;
				}
			}

			currentValue = static_cast<float>(value);

			return !ended;
		}
	};

	inline unsigned int mixColors(unsigned int first, unsigned int second, float percent)
	{
		unsigned char alpha0 = (first >> 24) & 0xFF;   // NOLINT
		unsigned char blue0 = (first >> 16) & 0xFF;    // NOLINT
		unsigned char green0 = (first >> 8) & 0xFF;    // NOLINT
		unsigned char red0 = first & 0xFF;             // NOLINT

		unsigned char alpha1 = (second >> 24) & 0xFF;   // NOLINT
		unsigned char blue1 = (second >> 16) & 0xFF;    // NOLINT
		unsigned char green1 = (second >> 8) & 0xFF;    // NOLINT
		unsigned char red1 = second & 0xFF;             // NOLINT

		unsigned char alpha = (unsigned char)(alpha0 * (1.0 - percent) + alpha1 * percent);
		unsigned char blue = (unsigned char)(blue0 * (1.0 - percent) + blue1 * percent);
		unsigned char green = (unsigned char)(green0 * (1.0 - percent) + green1 * percent);
		unsigned char red = (unsigned char)(red0 * (1.0 - percent) + red1 * percent);

		return (alpha << 24) | (blue << 16) | (green << 8) | red;   // NOLINT
	}
}   // namespace OldAnimation
