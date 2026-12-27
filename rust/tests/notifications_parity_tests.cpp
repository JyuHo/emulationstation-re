// Compares the notifications of the window in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldNotifications.h"

#include "ComponentState.h"
#include "es_rust.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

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

	float fade()
	{
		return below(3) == 0 ? 0.0f : static_cast<float>(below(256)) / 255.0f;
	}

	float size(int limit)
	{
		return below(3) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 1000)) / 997.0f;
	}

	void durations()
	{
		const int wanted = below(12000) - 2000;
		const int seconds = below(140) - 10;
		check(OldNotifications::duration(wanted, seconds) == es_message_duration(wanted, seconds), "duration " + std::to_string(wanted) + " " + std::to_string(seconds));
	}

	// the constructor of GuiInfoPopup
	void popupWindow(EsComponent* popup, int duration)
	{
		const int32_t screen[2] = { 320 + below(3600), 240 + below(2000) };
		const float measured[2] = { size(4000), size(600) };
		float room[2] = { measured[0], measured[1] };
		if (room[0] > screen[0] * 0.9f)
			room[0] = screen[0] * 0.9f;
		if (room[1] > screen[1] * 0.2f)
			room[1] = screen[1] * 0.2f;
		const float expected[2] = { room[0] + (int)(screen[0] * 0.03f), room[1] + (int)(screen[1] * 0.02f) };

		float text[2] = { measured[0], measured[1] };
		float window[2];
		es_popup_init(popup, &screen, duration, &text, &window);
		check(std::equal(text, text + 2, room) && std::equal(window, window + 2, expected), "size of a message");

		popup->place.size[0] = window[0];
		popup->place.size[1] = window[1];
		for (const bool isRight : { false, true })
		{
			const float x = isRight ? screen[0] * 0.98f - window[0] : screen[0] * 0.5f - window[0] * 0.5f;
			float place[2];
			es_popup_place(popup, isRight, &place);
			check(place[0] == x && place[1] == screen[1] * 0.02f, "place of a message");
		}
	}

	void messages()
	{
		OldNotifications::InfoPopup old;
		old.mDuration = below(2) == 0 ? below(1500) : 2000;
		int time = 1 + below(100000);
		const int start = time;
		ComponentState popup;
		popupWindow(popup.get(), old.mDuration);
		for (int i = 0; i < 40 && old.mRunning; ++i)
		{
			old.update(time);
			es_popup_wait(popup.get(), time);
			const EsNotificationLook now = es_popup_look(popup.get());
			const bool isSame = old.mRunning == now.isRunning && old.mFadeOut == now.gone && (!old.mRunning || (old.mOpacity == now.opacity && old.mScale == now.opacity / 255.0f));
			check(isSame, "message after " + std::to_string(time - start) + " of " + std::to_string(old.mDuration));
			time += below(4) == 0 ? below(400) : below(40);
		}
	}

	void progress()
	{
		OldNotifications::AsyncNotification old;
		EsProgress now = { 0, 0, false, { true, 200, 0.0f } };
		const int end = below(60);
		for (int i = 0; i < 100 && old.mRunning; ++i)
		{
			if (i == end)
			{
				old.close();
				now.isClosing = true;
				now.time = -1;
			}
			const int time = below(50) == 0 ? 300000 : below(40);
			old.update(time);
			es_progress_wait(&now, time);
			check(old.mRunning == now.look.isRunning && old.mFadeOut == now.look.gone && old.mOpacity == now.look.opacity, "progress " + std::to_string(i) + " closed at " + std::to_string(end));
		}
	}

	void messagePlaces()
	{
		std::vector<OldNotifications::Popup> popups;
		std::vector<EsMessage> list;
		for (int count = below(7); count > 0; --count)
		{
			popups.push_back({ size(200), fade(), below(2) == 0 });
			list.push_back({ popups.back().height, popups.back().fadeOut, popups.back().isRight });
		}
		const int height = 240 + below(2000);
		std::vector<float> places(list.size());
		es_message_places(height * 0.02f, { list.data(), list.size() }, places.data());
		check(OldNotifications::layoutNotificationPopups(height, popups) == places, "places of " + std::to_string(list.size()) + " messages");
	}

	void progressPlaces()
	{
		std::vector<OldNotifications::Child> children;
		std::vector<EsProgressBox> list;
		for (int count = below(6); count > 0; --count)
		{
			children.push_back({ size(500), size(150), fade(), below(2) == 0 });
			const auto& child = children.back();
			list.push_back({ { child.width, child.height }, child.fading, child.isClosing });
		}
		const int32_t screen[2] = { 320 + below(3600), 240 + below(2000) };
		const float translation[2] = { below(3) == 0 ? size(300) - 150 : 0.0f, below(3) == 0 ? size(300) - 150 : 0.0f };
		const int32_t corner[2] = { (int)translation[0], (int)translation[1] };

		const auto old = OldNotifications::renderAsyncNotifications(screen[0], screen[1], translation, children);
		std::vector<EsProgressPlace> now(list.size());
		es_progress_places(screen, corner, { list.data(), list.size() }, now.data());
		for (size_t i = 0; i < now.size(); ++i)
		{
			const auto& [position, clip, hasClip] = now[i];
			const bool isSame = old[i].x == position[0] && old[i].y == position[1] && old[i].hasClip == hasClip && std::equal(old[i].clip.begin(), old[i].clip.end(), clip);
			check(isSame, "place of the download " + std::to_string(i) + " in " + std::to_string(screen[0]) + " x " + std::to_string(screen[1]));
		}
	}

	void volumes()
	{
		OldNotifications::VolumeInfo old;
		EsVolume now = { -1, 0, -1 };
		bool isVisible = false;
		int pauses = 0;
		int volume = below(101);
		for (int i = 0; i < 200; ++i)
		{
			if (below(20) == 0)
				volume = below(101);
			const int time = below(10) == 0 ? below(3000) : below(45);
			old.update(time, volume);

			// As VolumeInfoComponent::update
			if (es_volume_wait(&now, time) && isVisible)
			{
				isVisible = false;
				pauses--;
			}
			if (es_volume_is_check_time(&now, time) && volume != now.level && es_volume_set(&now, volume) && !isVisible)
			{
				isVisible = true;
				pauses++;
			}
			check(old.mDisplayTime == now.shown && old.mVolume == now.level && old.mCheckTime == now.sinceCheck && old.mVisible == isVisible && old.mPauses == pauses, "volume " + std::to_string(i));
			check(now.shown < 0 || old.opacity() == es_volume_opacity(&now), "opacity of the volume after " + std::to_string(now.shown));
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 30000; ++i)
	{
		durations();
		messages();
		progress();
		messagePlaces();
		progressPlaces();
		volumes();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
