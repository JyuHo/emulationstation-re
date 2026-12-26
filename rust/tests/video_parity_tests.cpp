// Compares the playing of the videos in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_video.h"
#include "reference/OldVideo.h"

#include <iterator>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// As VideoComponentPlayback.cpp does it. What it plays is in `old`, that has the same state before each step.
	struct Component
	{
		EsPlayback playback = {};
		OldVideo::Component vlc;   // for what is around, and for what VLC does to the state

		template <typename Call>
		void ask(Call call)
		{
			vlc.mIsPlaying = playback.isPlaying;
			vlc.mIsWaitingForVideoToStart = playback.isWaiting;
			vlc.mStartDelayed = playback.isDelayed;
			call();
			playback.isPlaying = vlc.mIsPlaying;
			playback.isWaiting = vlc.mIsWaitingForVideoToStart;
			playback.isDelayed = vlc.mStartDelayed;
		}

		void startVideo()
		{
			ask([this]
			    { vlc.startVideo(); });
			es_video_settle(&playback);
		}

		[[nodiscard]] unsigned delay() const
		{
			return vlc.isInstant ? 0 : vlc.startDelay;
		}

		void manageState()
		{
			const bool isOnScreen = vlc.isShowing && !vlc.mScreensaverActive && vlc.mVisible;
			const EsVideoView view = { isOnScreen && vlc.mIsTopWindow && vlc.mEnabled, isOnScreen, vlc.mVideoPath != vlc.mPlayingVideoPath };
			const EsVideoInterruption interruption = es_video_interruption(&playback, &view);
			if (interruption == ES_VIDEO_PAUSE)
				ask([this]
				    { vlc.pauseVideo(); });
			else if (interruption == ES_VIDEO_STOP)
				ask([this]
				    { vlc.stopVideo(); });

			if (playback.isPlaying || !view.isShown || vlc.mVideoPath == 0)
				return;

			bool isPaused = false;
			ask([&]
			    { isPaused = vlc.isPaused(); });
			if (isPaused)
			{
				ask([this]
				    { vlc.resumeVideo(); });
				return;
			}
			const EsVideoStart start = es_video_start(&playback, delay(), vlc.now);
			if (start == ES_VIDEO_ALREADY_ASKED)
				return;
			vlc.mPlayingVideoPath = vlc.mVideoPath;
			if (start == ES_VIDEO_NOW)
				startVideo();
		}
	};

	void checkPlaying()
	{
		OldVideo::Component old;
		Component now;
		old.startDelay = now.vlc.startDelay = below(3) == 0 ? 0 : static_cast<unsigned>(below(300));
		old.isInstant = now.vlc.isInstant = below(6) == 0;

		std::string steps;
		for (int i = 0; i < 40; ++i)
		{
			const int step = below(12);
			steps += std::to_string(step) + " ";
			const auto both = [&](auto change)
			{
				change(old);
				change(now.vlc);
			};
			const bool value = below(3) != 0;
			const int number = below(3);
			const int elapsed = below(200);
			both([&](OldVideo::Component& component)
			    {
				component.now += static_cast<unsigned>(elapsed);
				if (step == 0) component.mVideoPath = number;
				if (step == 1) component.isShowing = value;
				if (step == 2) component.mScreensaverActive = !value;
				if (step == 3) component.mIsTopWindow = value;
				if (step == 4) component.mVisible = value;
				if (step == 5) component.mEnabled = value;
				if (step == 6) component.startsAtOnce = !value; });

			if (step == 7 || step == 8)
			{
				old.handleStartDelay();
				if (es_video_is_due(&now.playback, now.vlc.now))
					now.startVideo();
			}
			else if (step == 9 && !old.mIsPlaying && old.mIsWaitingForVideoToStart)   // the first picture
			{
				old.onVideoStarted();
				es_video_started(&now.playback, now.delay() != 0);
			}
			else
			{
				old.update(elapsed);
				now.manageState();
				es_video_advance(&now.playback, elapsed);
			}

			const EsPlayback& state = now.playback;
			const bool same = old.mFadeIn == state.fade && old.mStartDelayed == state.isDelayed && old.mStartTime == state.startTime && old.mIsPlaying == state.isPlaying &&
			    old.mIsWaitingForVideoToStart == state.isWaiting && old.mPlayingVideoPath == now.vlc.mPlayingVideoPath && old.calls == now.vlc.calls;
			check(same, "steps " + steps + ": " + old.calls + "/ " + now.vlc.calls);
			if (!same)
				return;
		}
	}

	void checkLook()
	{
		const float fade = below(20) == 0 ? static_cast<float>(below(2)) : static_cast<float>(below(1000001)) / 1000000.0f;
		const auto own = static_cast<uint8_t>(below(256));
		const bool hasStoryboard = below(2) == 0;
		check(OldVideo::snapshotOpacity(fade, own, hasStoryboard) == es_video_snapshot_opacity(fade, own, hasStoryboard), "opacity at " + std::to_string(fade));
		for (int effect = 0; effect < 4; ++effect)
			check(OldVideo::effectScale(effect, fade) == es_video_effect_scale(static_cast<uint8_t>(effect), fade), "effect " + std::to_string(effect) + " at " + std::to_string(fade));
	}

	void checkSubtitles()
	{
		static const char* NAMES[] = { "", "Sonic", "Pokémon", "a\nb", "100 %s" };
		const std::string game = NAMES[below(std::size(NAMES))];
		const std::string system = NAMES[below(std::size(NAMES))];
		const int end = below(200) - 20;
		const bool always = below(2) == 0;
		const auto view = [](const std::string& text)
		{ return EsText{ reinterpret_cast<const uint8_t*>(text.data()), text.size() }; };
		std::string now;
		es_video_subtitles(view(game), view(system), end, always, &now, [](void* out, const uint8_t* data, size_t length)
		    { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); });
		check(now == OldVideo::subtitle(game.c_str(), system.c_str(), always, end), "subtitles of " + game);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
	{
		checkPlaying();
		checkSubtitles();
	}
	for (int i = 0; i < 1000000; ++i)
		checkLook();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
