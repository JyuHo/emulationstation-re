#pragma once
// The C++ code that es-utils/src/window_notifications.rs replaced: WindowNotifications.cpp before it delegated its
// queue and decisions to Rust. PowerSaver, AudioManager, GuiInfoPopup and AsyncNotificationComponent are side effects
// that the test records as actions, and the looks of the popups and downloads are simulated.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace OldWindowNotifications
{
	enum class ActionKind : uint8_t
	{
		PausePower = 0,
		ResumePower = 1,
		CreatePopup = 2,
		RemovePopup = 3,
		LayoutPopups = 4,
		RemoveAsync = 5,
		ResetSongTitleChanged = 6,
	};

	struct Action
	{
		ActionKind kind = ActionKind::PausePower;
		size_t id = 0;
		std::string message;
		int duration = 0;
		bool corner = false;
	};

	inline bool operator==(const Action& a, const Action& b)
	{
		return a.kind == b.kind && a.id == b.id && a.message == b.message && a.duration == b.duration && a.corner == b.corner;
	}

	// The duration fallback of the notifications when a message is queued
	inline int messageDuration(int duration, int displayTitlesTime)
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

	struct PopupLook
	{
		bool isRunning;
		float gone;
	};

	struct PopupSim
	{
		int elapsed = 0;
		int life = 0;
		bool fades = false;

		PopupLook update(int deltaTime)
		{
			elapsed += deltaTime;
			if (elapsed > life)
				return { false, 1.0f };
			return { true, fades && elapsed * 2 >= life ? 0.5f : 0.0f };
		}
	};

	inline PopupSim popupSim(size_t id, int /*duration*/)
	{
		PopupSim sim;
		sim.life = 60 + static_cast<int>(id % 5) * 70;
		sim.fades = (id % 2) == 0;
		return sim;
	}

	struct AsyncSim
	{
		int elapsed = 0;
		int life = 0;

		bool update(int deltaTime)
		{
			elapsed += deltaTime;
			return elapsed <= life;
		}
	};

	inline AsyncSim asyncSim(size_t id)
	{
		AsyncSim sim;
		sim.life = 40 + static_cast<int>(id % 4) * 60;
		return sim;
	}

	struct Message
	{
		std::string first;
		int second = 0;
		bool corner = false;
	};

	struct Popup
	{
		size_t id = 0;
		std::string message;
		bool corner = false;
		PopupSim sim;
	};

	struct Async
	{
		size_t id = 0;
		AsyncSim sim;
	};

	struct WindowNotifications
	{
		std::vector<Message> mNotificationMessages;
		std::vector<Popup> mNotificationPopups;
		std::vector<Async> mAsyncNotificationComponent;
		size_t nextPopupId = 1;
		size_t nextAsyncId = 1;
		std::vector<Action> actions;

		void queueNotificationMessage(const std::string& message, int duration, bool corner, int titlesSeconds)
		{
			Message msg;
			msg.first = message;
			msg.second = messageDuration(duration, titlesSeconds);
			msg.corner = corner;
			mNotificationMessages.push_back(msg);
		}

		void processNotificationMessages()
		{
			if (mNotificationMessages.empty())
				return;

			Message msg = mNotificationMessages.back();
			mNotificationMessages.pop_back();

			if (mNotificationPopups.empty())
				actions.push_back({ ActionKind::PausePower });

			const size_t id = nextPopupId++;
			mNotificationPopups.push_back({ id, msg.first, msg.corner, popupSim(id, msg.second) });
			actions.push_back({ ActionKind::CreatePopup, id, msg.first, msg.second, msg.corner });

			layoutNotificationPopups();
		}

		void stopNotificationPopups()
		{
			if (mNotificationPopups.empty())
				return;

			for (const auto& popup : mNotificationPopups)
				actions.push_back({ ActionKind::RemovePopup, popup.id });

			mNotificationPopups.clear();
			actions.push_back({ ActionKind::ResumePower });
		}

		void updateNotificationPopups(int deltaTime)
		{
			bool changed = false;

			for (int i = static_cast<int>(mNotificationPopups.size()) - 1; i >= 0; i--)
			{
				const PopupLook look = mNotificationPopups[i].sim.update(deltaTime);

				if (!look.isRunning)
				{
					actions.push_back({ ActionKind::RemovePopup, mNotificationPopups[i].id });
					mNotificationPopups.erase(mNotificationPopups.begin() + i);
					changed = true;
				}
				else if (look.gone != 0)
					changed = true;
			}

			if (changed)
			{
				if (mNotificationPopups.empty())
					actions.push_back({ ActionKind::ResumePower });
				else
					layoutNotificationPopups();
			}
		}

		void layoutNotificationPopups()
		{
			actions.push_back({ ActionKind::LayoutPopups });
		}

		void processSongTitleNotifications(bool songNameChanged, bool titlesEnabled, const std::string& songName, int titlesSeconds)
		{
			if (!songNameChanged)
				return;

			if (titlesEnabled && !songName.empty())
			{
				for (int i = static_cast<int>(mNotificationPopups.size()) - 1; i >= 0; i--)
				{
					if (mNotificationPopups[i].message.find("\xEF\x80\xA8") != std::string::npos)
					{
						actions.push_back({ ActionKind::RemovePopup, mNotificationPopups[i].id });
						mNotificationPopups.erase(mNotificationPopups.begin() + i);
					}
				}

				queueNotificationMessage("\xEF\x80\xA8  " + songName, -1, false, titlesSeconds);
			}

			actions.push_back({ ActionKind::ResetSongTitleChanged });
		}

		size_t createAsyncNotificationComponent()
		{
			const size_t id = nextAsyncId++;
			mAsyncNotificationComponent.push_back({ id, asyncSim(id) });

			if (mAsyncNotificationComponent.size() == 1)
				actions.push_back({ ActionKind::PausePower });

			return id;
		}

		void updateAsyncNotifications(int deltaTime)
		{
			bool changed = false;

			for (int i = static_cast<int>(mAsyncNotificationComponent.size()) - 1; i >= 0; i--)
			{
				const bool isRunning = mAsyncNotificationComponent[i].sim.update(deltaTime);

				if (!isRunning)
				{
					actions.push_back({ ActionKind::RemoveAsync, mAsyncNotificationComponent[i].id });
					mAsyncNotificationComponent.erase(mAsyncNotificationComponent.begin() + i);
					changed = true;
				}
			}

			if (changed && mAsyncNotificationComponent.empty())
				actions.push_back({ ActionKind::ResumePower });
		}
	};
}   // namespace OldWindowNotifications
