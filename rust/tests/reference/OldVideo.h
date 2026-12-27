#pragma once
// The C++ code that es-utils/src/video.rs replaced: VideoComponentPlayback.cpp, and parts of VideoComponent.cpp,
// VideoComponentRender.cpp, VideoVlcRender.cpp and VideoVlcControls.cpp. What VLC and the clock do is given by the test.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace OldVideo
{
	constexpr int FADE_TIME_MS = 400;
	constexpr long double MATHPI = 3.141592653589793238462643383279502884L;

	inline float lerp(const float _start, const float _end, const float _fraction)
	{
		return (_start + ((_end - _start) * std::clamp(_fraction, 0.0f, 1.0f)));
	}

	inline float easeOutCubic(const float _t)
	{
		float f = lerp(0, 1.01, 1 - pow(1 - _t, 3));
		return f >= 1.0 ? 1.0 : f;
	}

	struct Component
	{
		float mFadeIn = 0.0f;
		bool mStartDelayed = false;
		unsigned mStartTime = 0;
		bool mIsPlaying = false;
		bool mIsWaitingForVideoToStart = false;

		int mVideoPath = 0;   // 0: none
		int mPlayingVideoPath = 0;
		unsigned startDelay = 0;
		bool isInstant = false;
		bool isShowing = true, mScreensaverActive = false, mIsTopWindow = true, mVisible = true, mEnabled = true;

		unsigned now = 0;
		bool hasMedia = false;
		bool startsAtOnce = false;
		std::string calls;

		void startVideo()
		{
			calls += "start ";
			mPlayingVideoPath = mVideoPath;
			hasMedia = true;
			if (startsAtOnce)
				mIsPlaying = true;
		}

		void stopVideo()
		{
			calls += "stop ";
			if (!hasMedia)
				return;
			mIsPlaying = false;
			mIsWaitingForVideoToStart = false;
			mStartDelayed = false;
			hasMedia = false;
		}

		void pauseVideo()
		{
			calls += "pause ";
			if (!mIsPlaying && !mIsWaitingForVideoToStart && !mStartDelayed)
				return;
			mIsPlaying = false;
			mIsWaitingForVideoToStart = false;
			mStartDelayed = false;
		}

		void resumeVideo()
		{
			calls += "resume ";
			mIsPlaying = true;
		}

		bool isPaused() const
		{
			return !mIsPlaying && !mIsWaitingForVideoToStart && !mStartDelayed && hasMedia;
		}

		void handleStartDelay()
		{
			// Only play if any delay has timed out
			if (!mStartDelayed || mIsWaitingForVideoToStart)
				return;

			// Timeout not yet completed
			if (mStartTime > now)
				return;

			// Completed
			mStartDelayed = false;
			// Clear the playing flag so startVideo works
			mIsPlaying = false;

			mIsWaitingForVideoToStart = true;

			startVideo();

			if (mIsPlaying)
				mIsWaitingForVideoToStart = false;
		}

		void onVideoStarted()
		{
			mIsWaitingForVideoToStart = false;

			if (startDelay == 0 || isInstant)
			{
				mFadeIn = 1.0f;
				mIsPlaying = true;
			}
			else
			{
				mFadeIn = 0.0f;
				mIsPlaying = true;
			}
		}

		void startVideoWithDelay()
		{
			// If not playing then either start the video or initiate the delay
			if (mIsPlaying || mStartDelayed || mIsWaitingForVideoToStart)
				return;

			// Set the video that we are going to be playing so we don't attempt to restart it
			mPlayingVideoPath = mVideoPath;

			if (startDelay == 0 || isInstant)
			{
				// No delay. Just start the video
				mStartDelayed = false;
				mIsPlaying = false;

				mIsWaitingForVideoToStart = true;

				startVideo();

				if (mIsPlaying)
					mIsWaitingForVideoToStart = false;
			}
			else
			{
				// Configure the start delay
				mStartDelayed = true;
				mFadeIn = 0.0f;
				mStartTime = now + startDelay;
			}
		}

		void update(int deltaTime)
		{
			manageState();

			if (mIsPlaying)
			{
				if (mStartDelayed)
				{
					unsigned ticks = now;
					if (mStartTime > ticks)
					{
						unsigned diff = mStartTime - ticks;
						if (diff < FADE_TIME_MS)
						{
							mFadeIn = (float)diff / (float)FADE_TIME_MS;
							return;
						}
					}
				}

				// If the fade in is less than 1 then increment it
				if (mFadeIn < 1.0f)
				{
					mFadeIn += deltaTime / (float)FADE_TIME_MS;
					if (mFadeIn > 1.0f)
						mFadeIn = 1.0f;
				}
			}
		}

		void manageState()
		{
			if (mIsWaitingForVideoToStart && mIsPlaying)
				mIsWaitingForVideoToStart = false;

			bool show = isShowing && !mScreensaverActive && mIsTopWindow && mVisible && mEnabled;
			if (!show)
				mStartDelayed = false;

			// See if we're already playing
			if (mIsPlaying || mIsWaitingForVideoToStart)
			{
				// If we are not on display then stop the video from playing
				if (!show)
				{
					mIsWaitingForVideoToStart = false;
					mStartDelayed = false;

					if ((!mIsTopWindow || !mEnabled) && isShowing && !mScreensaverActive && mIsPlaying && mVisible)
						pauseVideo();
					else
						stopVideo();
				}
				else
				{
					if (mVideoPath != mPlayingVideoPath)
					{
						mStartDelayed = false;
						mIsWaitingForVideoToStart = false;
						stopVideo();
					}
				}
			}
			// Need to recheck variable rather than 'else' because it may be modified above
			if (!mIsPlaying)
			{
				// If we are on display then see if we should start the video
				if (show && mVideoPath != 0)
				{
					if (isPaused())
						resumeVideo();
					else
						startVideoWithDelay();
				}
			}
		}
	};

	inline float snapshotOpacity(float mFadeIn, unsigned char opacity, bool hasStoryBoard)
	{
		float t = 1.0 - mFadeIn;
		t -= 1;   // cubic ease out
		t = lerp(0, 1, t * t * t + 1);

		if (hasStoryBoard)
			t = (t * 255.0f);
		else
			t = (t * (float)opacity);
		return t;
	}

	inline float effectScale(int effect, float mFadeIn)
	{
		if (effect == 2 && mFadeIn > 0.0 && mFadeIn < 1.0)
			return easeOutCubic(mFadeIn);
		if (effect == 1 && mFadeIn > 0.0 && mFadeIn < 1.0)
			return sin((MATHPI / 2.0) * mFadeIn) + sin(MATHPI * mFadeIn) / 2.0;
		return 1.0f;
	}

	inline std::string subtitle(const char* gameName, const char* systemName, bool always, int end)
	{
		std::string result;
		char line[400];
		const auto add = [&](auto... parts)
		{
			snprintf(line, sizeof(line), parts...);
			result += line;
		};
		if (always)
			add("1\n00:00:01,000 --> 00:00:%d,000\n", end);
		else
			add("1\n00:00:01,000 --> 00:00:08,000\n%s", "");

		add("%s\n", gameName);
		add("<i>%s</i>\n\n", systemName);

		if (!always && end > 12)
			add("2\n00:00:%d,000 --> 00:00:%d,000\n%s\n<i>%s</i>\n", end - 4, end, gameName, systemName);
		return result;
	}
}   // namespace OldVideo
