#pragma once
// The C++ code that es-utils/src/notifications.rs replaced: parts of GuiInfoPopup.cpp, AsyncNotificationComponent.cpp,
// VolumeInfoComponent.cpp and WindowNotifications.cpp.

#include "math/Misc.h"

#include <array>
#include <vector>

namespace OldNotifications
{
	inline int duration(int duration, int displayTitlesTime)
	{
		if (duration <= 0)
		{
			duration = displayTitlesTime;
			if (duration <= 2 || duration > 120)
				duration = 10;

			duration *= 1000;
		}
		return duration;
	}

	struct InfoPopup
	{
		int mStartTime = 0;
		int mDuration = 0;
		bool mRunning = true;
		float mFadeOut = 0;
		int mOpacity = -1;
		float mScale = -1;

		void update(int curTime)
		{
			// we only init the actual time when we first start to render
			if (mStartTime == 0)
				mStartTime = curTime;
			else if (curTime - mStartTime > mDuration || curTime < mStartTime)
			{
				// If we're past the popup duration, no need to render or if SDL reset : Stop
				mRunning = false;
				mFadeOut = 1.0;
				return;
			}

#define FADE_DURATION 250

			// compute fade in effect
			int alpha = 255;

			if (curTime - mStartTime <= FADE_DURATION)
				alpha = ((curTime - mStartTime) * 255 / FADE_DURATION);
			else if (curTime - mStartTime >= mDuration - FADE_DURATION)
			{
				alpha = ((-(curTime - mStartTime - mDuration) * 255) / FADE_DURATION);
				mFadeOut = (float)(255 - alpha) / 255.0;
			}

			alpha = (int)(Math::easeOutCubic(alpha / 255.0f) * 255.0f);

			mOpacity = (unsigned char)alpha;
			mScale = alpha / 255.0f;
		}
	};

	struct AsyncNotification
	{
		bool mRunning = true;
		bool mClosing = false;
		float mFadeOut = 0;
		int mFadeTime = 0;
		int mFadeOutOpacity = 0;
		unsigned char mOpacity = 200;

		void close()
		{
			mClosing = true;
			mFadeTime = -1;
		}

		void update(int deltaTime)
		{
			if (mClosing && mFadeTime == -1)
			{
				mFadeOutOpacity = mOpacity;
				mFadeTime = 0;
				return;
			}
			else if (mFadeTime < 500000)
				mFadeTime += deltaTime;

			int alpha = 200;
			int duration = 500;

			if (mClosing)
			{
				if (mFadeTime <= duration)
				{
					alpha = ((duration - mFadeTime) * 255 / duration);
					mFadeOut = (float)(255 - alpha) / 255.0;
					alpha = (alpha * mFadeOutOpacity) / 255;
				}
				else
				{
					mRunning = false;
					mFadeOut = 0;
				}
			}
			else
			{
				if (mFadeTime <= duration)
				{
					int dt = ((duration - mFadeTime) * 255 / duration);
					mFadeOut = (float)(255 - dt) / 255.0;
					alpha = (mFadeTime * alpha / duration);
				}
				else
					mFadeOut = 0;
			}

			mOpacity = (unsigned char)alpha;
		}
	};

	struct Popup
	{
		float height;
		float fadeOut;
		bool isRight;
	};

	inline std::vector<float> layoutNotificationPopups(int screenHeight, const std::vector<Popup>& popups)
	{
		std::vector<float> places;
		float top = screenHeight * 0.02f;
		int paddingY = (int)top;

		// the centered popups and the corner ones are two separate stacks
		float centerY = top;
		float cornerY = top;

		for (const auto& popup : popups)
		{
			float& posY = popup.isRight ? cornerY : centerY;

			float fadingOut = popup.fadeOut;
			if (fadingOut != 0)
			{
				// cubic ease in
				fadingOut = fadingOut - 1;
				fadingOut = Math::lerp(0, 1, fadingOut * fadingOut * fadingOut + 1);

				posY -= (popup.height + paddingY) * fadingOut;
			}

			places.push_back(posY);
			posY += popup.height + paddingY;
		}
		return places;
	}

	struct Child
	{
		float width;
		float height;
		float fading;
		bool isClosing;
	};

	struct Place
	{
		float x = 0;
		float y = 0;
		std::array<int, 4> clip = {};
		bool hasClip = false;
	};

	// "translation" is the one of the window. The numbers of the clip went to the "int" of Vector2i
	inline std::vector<Place> renderAsyncNotifications(int screenWidth, int screenHeight, const float (&translation)[2], const std::vector<Child>& children)
	{
#define PADDING_H (screenWidth * 0.01)

		std::vector<Place> places;
		float posY = screenHeight * 0.02f;

		bool first = true;
		for (const auto& child : children)
		{
			Place place;
			float posX = screenWidth * 0.99f - child.width;

			float offset = child.height + PADDING_H;

			float fadingOut = child.fading;
			if (fadingOut != 0)
			{
				// cubic ease in
				fadingOut = fadingOut - 1;
				fadingOut = Math::lerp(0, 1, fadingOut * fadingOut * fadingOut + 1);

				if (child.isClosing)
				{
					place.x = posX;
					place.y = posY - (offset * fadingOut);
					offset = offset - (offset * fadingOut);

					place.clip[0] = (int)translation[0] + posX - PADDING_H;
					place.clip[1] = (int)translation[1] + (first ? 0 : posY);
					place.clip[2] = (int)child.width + 2 * PADDING_H;
					place.clip[3] = (int)child.height + (first ? posY : 0);
					place.hasClip = true;
				}
				else
				{
					place.x = posX + (child.width * (1.0 - fadingOut));
					place.y = posY;
				}
			}
			else
			{
				place.x = posX;
				place.y = posY;
			}

			places.push_back(place);

			posY += offset;
			first = false;
		}
		return places;
	}

	struct VolumeInfo
	{
		int mDisplayTime = -1;
		int mVolume = -1;
		int mCheckTime = 0;
		bool mVisible = false;
		int mPauses = 0;

		void update(int deltaTime, int volume)
		{
			if (mDisplayTime >= 0)
			{
				mDisplayTime += deltaTime;
				if (mDisplayTime > 2650 + 250)
				{
					mDisplayTime = -1;

					if (mVisible)
					{
						mVisible = false;
						mPauses--;
					}
				}
			}

			mCheckTime += deltaTime;
			if (mCheckTime < 40)
				return;

			mCheckTime = 0;

			if (volume != mVolume)
			{
				bool firstTime = (mVolume < 0);

				mVolume = volume;

				if (!firstTime)
				{
					mDisplayTime = 0;

					if (!mVisible)
					{
						mVisible = true;
						mPauses++;
					}
				}
			}
		}

		int opacity() const
		{
			return 255 - Math::max(0, (mDisplayTime - 2650) * 255 / 250);
		}
	};
}   // namespace OldNotifications
