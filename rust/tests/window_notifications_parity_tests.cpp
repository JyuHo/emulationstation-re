// Compares the notifications of the window in Rust (es-utils/src/window_notifications.rs, through
// es_rust_window_notifications.h) with the C++ code that WindowNotifications.cpp used before delegating its queue and
// decisions to Rust (reference/OldWindowNotifications.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldWindowNotifications.h"

#include "es_rust_window_notifications.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20270101);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <typename T, size_t N>
	T one(const T (&items)[N])
	{
		return items[below(static_cast<int>(N))];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			printf("FAILED %s\n", what.c_str());
	}

	struct Host
	{
		std::vector<OldWindowNotifications::Action> actions;
		std::map<size_t, OldWindowNotifications::PopupSim> popups;
		std::map<size_t, OldWindowNotifications::AsyncSim> asyncs;
	};

	void onEmit(void* context, const EsWindowNotificationAction* action)
	{
		Host& host = *static_cast<Host*>(context);

		OldWindowNotifications::Action item;
		item.kind = static_cast<OldWindowNotifications::ActionKind>(action->kind);
		item.id = action->id;
		item.message = text(action->message);
		item.duration = action->duration;
		item.corner = action->corner;

		if (item.kind == OldWindowNotifications::ActionKind::CreatePopup)
			host.popups[item.id] = OldWindowNotifications::popupSim(item.id, item.duration);
		else if (item.kind == OldWindowNotifications::ActionKind::RemovePopup)
			host.popups.erase(item.id);
		else if (item.kind == OldWindowNotifications::ActionKind::RemoveAsync)
			host.asyncs.erase(item.id);

		host.actions.push_back(std::move(item));
	}

	EsNotificationLook onUpdatePopup(void* context, size_t id, int32_t deltaTime)
	{
		Host& host = *static_cast<Host*>(context);
		auto it = host.popups.find(id);
		if (it == host.popups.end())
			return { false, 0, 1.0f };

		const OldWindowNotifications::PopupLook look = it->second.update(deltaTime);
		return { look.isRunning, 0, look.gone };
	}

	bool onUpdateAsync(void* context, size_t id, int32_t deltaTime)
	{
		Host& host = *static_cast<Host*>(context);
		auto it = host.asyncs.find(id);
		if (it == host.asyncs.end())
			return false;

		return it->second.update(deltaTime);
	}

	struct Harness
	{
		OldWindowNotifications::WindowNotifications old;
		EsWindowNotifications* rust = es_window_notifications_new();
		Host host;
		size_t compared = 0;
		std::string trial;

		Harness()
		{
			trial = "trial";
		}

		~Harness()
		{
			es_window_notifications_free(rust);
		}

		Harness(const Harness&) = delete;
		Harness& operator=(const Harness&) = delete;

		void verify(const std::string& what)
		{
			const std::string label = trial + " " + what;
			check(old.actions.size() == host.actions.size(),
			    label + " action count " + std::to_string(old.actions.size()) + " != " + std::to_string(host.actions.size()));

			const size_t count = std::min(old.actions.size(), host.actions.size());
			for (size_t i = compared; i < count; ++i)
			{
				const auto& expected = old.actions[i];
				const auto& found = host.actions[i];
				if (!(expected == found))
				{
					check(false, label + " action " + std::to_string(i) + " kind " + std::to_string((int)expected.kind) + "/" + std::to_string((int)found.kind) + " id " + std::to_string(expected.id) + "/" + std::to_string(found.id) + " message '" + expected.message + "'/'" + found.message + "' duration " + std::to_string(expected.duration) + "/" + std::to_string(found.duration) + " corner " + std::to_string(expected.corner) + "/" + std::to_string(found.corner));
				}
			}
			compared = count;

			check(old.mNotificationMessages.size() == es_window_notifications_pending_messages(rust), label + " pending messages");
			check(old.mNotificationPopups.size() == es_window_notifications_popup_count(rust), label + " popup count");
			check(old.mAsyncNotificationComponent.size() == es_window_notifications_async_count(rust), label + " async count");
		}

		void queue(const std::string& message, int duration, bool corner, int titlesSeconds)
		{
			old.queueNotificationMessage(message, duration, corner, titlesSeconds);
			es_window_notifications_queue(rust, view(message), duration, corner, titlesSeconds);
			verify("queue '" + message + "' " + std::to_string(duration) + " " + std::to_string(corner) + " " + std::to_string(titlesSeconds));
		}

		void process()
		{
			old.processNotificationMessages();
			es_window_notifications_process_messages(rust, &host, onEmit);
			verify("process");
		}

		void stop()
		{
			old.stopNotificationPopups();
			es_window_notifications_stop_popups(rust, &host, onEmit);
			verify("stop");
		}

		void updatePopups(int deltaTime)
		{
			old.updateNotificationPopups(deltaTime);
			es_window_notifications_update_popups(rust, &host, deltaTime, onEmit, onUpdatePopup);
			verify("update popups " + std::to_string(deltaTime));
		}

		void songTitle(bool changed, bool titlesEnabled, const std::string& songName, int titlesSeconds)
		{
			old.processSongTitleNotifications(changed, titlesEnabled, songName, titlesSeconds);
			es_window_notifications_process_song_titles(rust, changed, titlesEnabled, view(songName), titlesSeconds, &host, onEmit);
			verify("song title " + std::to_string(changed) + " " + std::to_string(titlesEnabled) + " '" + songName + "' " + std::to_string(titlesSeconds));
		}

		size_t addAsync()
		{
			const size_t oldId = old.createAsyncNotificationComponent();
			const size_t id = es_window_notifications_add_async(rust, &host, onEmit);
			host.asyncs[id] = OldWindowNotifications::asyncSim(id);
			verify("add async");
			check(id == oldId, trial + " async id " + std::to_string(id) + " != " + std::to_string(oldId));
			return id;
		}

		void updateAsyncNotifications(int deltaTime)
		{
			old.updateAsyncNotifications(deltaTime);
			es_window_notifications_update_async(rust, &host, deltaTime, onEmit, onUpdateAsync);
			verify("update async " + std::to_string(deltaTime));
		}
	};

	std::string randomName()
	{
		static const char* const PIECES[] = { "", "a", "song", "x y", "\xEF\x80\xA8", "caf\xC3\xA9", " long name " };
		std::string name = one(PIECES);
		if (below(4) == 0)
			name.insert(below(static_cast<int>(name.size()) + 1), "\xEF\x80\xA8");
		if (below(3) == 0)
			name += one(PIECES);
		return name;
	}

	std::string randomMessage()
	{
		std::string message = randomName();
		if (below(4) == 0)
			message = "MSG " + message;
		return message;
	}

	int randomDuration()
	{
		static const int DURATIONS[] = { -5000, -1, 0, 1, 2, 3, 50, 999, 1000, 1001, 1500, 10000, 120000, 999999 };
		return one(DURATIONS);
	}

	int randomTitlesSeconds()
	{
		static const int TIMES[] = { -10, -1, 0, 1, 2, 3, 4, 5, 15, 60, 119, 120, 121, 500 };
		return one(TIMES);
	}

	int randomDelta()
	{
		static const int DELTAS[] = { 0, 1, 2, 5, 16, 30, 40, 50, 60, 90, 100, 120, 200, 400 };
		return one(DELTAS);
	}

	void targeted()
	{
		{
			Harness h;
			h.trial = "empty";
			h.process();
			h.stop();
			h.updatePopups(16);
			h.updateAsyncNotifications(16);
			h.songTitle(false, true, "X", 5);
		}

		{
			Harness h;
			h.trial = "queue";
			h.process();
			h.queue("A", -1, false, 5);
			h.queue("B", 1234, true, 5);
			h.queue("C", 0, false, 200);
			h.process();
			h.process();
			h.process();
			h.process();
			h.stop();
			h.stop();
		}

		{
			Harness h;
			h.trial = "popups";
			h.queue("one", 1000, false, 5);
			h.queue("two", 1000, false, 5);
			h.queue("three", 1000, false, 5);
			h.process();
			h.process();
			h.process();
			h.updatePopups(0);
			h.updatePopups(100);
			h.updatePopups(50);
			h.updatePopups(100);
			h.updatePopups(50);
			h.updatePopups(10);
		}

		{
			Harness h;
			h.trial = "stop";
			h.queue("a", 1000, false, 5);
			h.queue("b", 1000, true, 5);
			h.process();
			h.process();
			h.stop();
			h.stop();
		}

		{
			Harness h;
			h.trial = "song";
			h.queue("prefix \xEF\x80\xA8 song2", 1000, true, 5);
			h.queue("plain2", 1000, false, 5);
			h.queue("\xEF\x80\xA8  song1", 1000, false, 5);
			h.queue("plain", 1000, false, 5);
			for (int i = 0; i < 4; ++i)
				h.process();
			h.songTitle(false, true, "X", 5);
			h.songTitle(true, false, "X", 5);
			h.songTitle(true, true, "", 5);
			h.songTitle(true, true, "Title", 6);
			h.process();
			h.songTitle(true, true, "Other", 200);
			h.process();
			h.stop();
		}

		{
			Harness h;
			h.trial = "async";
			h.addAsync();
			h.addAsync();
			h.updateAsyncNotifications(0);
			h.updateAsyncNotifications(50);
			h.updateAsyncNotifications(60);
			h.addAsync();
			h.updateAsyncNotifications(60);
			h.updateAsyncNotifications(170);
			h.updateAsyncNotifications(10);
			h.addAsync();
			h.updateAsyncNotifications(1000);
		}
	}

	void randomScenario()
	{
		Harness h;
		h.trial = "random";
		for (int step = 0; step < 4 + below(40); ++step)
		{
			switch (below(10))
			{
			case 0:
			case 1:
				h.queue(randomMessage(), randomDuration(), below(3) == 0, randomTitlesSeconds());
				break;
			case 2:
			case 3:
				h.process();
				break;
			case 4:
			case 5:
				h.updatePopups(randomDelta());
				break;
			case 6:
				h.stop();
				break;
			case 7:
				h.songTitle(below(3) != 0, below(3) != 0, randomName(), randomTitlesSeconds());
				break;
			case 8:
				h.addAsync();
				break;
			case 9:
				h.updateAsyncNotifications(randomDelta());
				break;
			}
		}
	}
}   // namespace

int main()
{
	targeted();
	for (int i = 0; i < 5000; ++i)
		randomScenario();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
