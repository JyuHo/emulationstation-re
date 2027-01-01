#include "Window.h"

#include "AudioManager.h"
#include "Log.h"
#include "PowerSaver.h"
#include "components/AsyncNotificationComponent.h"
#include "es_rust_notifications.h"
#include "es_rust_window_notifications.h"
#include "guis/GuiInfoPopup.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

#include <mutex>
#include <utility>

std::mutex mNotificationMessagesLock;

void Window::displayNotificationMessage(const std::string& message, int duration)
{
	queueNotificationMessage(message, duration, false);
}

void Window::displayCornerNotificationMessage(const std::string& message, int duration)
{
	queueNotificationMessage(message, duration, true);
}

void Window::queueNotificationMessage(const std::string& message, int duration, bool corner)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	es_window_notifications_queue(mWindowNotifications, Utils::RustText::view(message), duration, corner,
	    Settings::getInstance()->getInt("audio.display_titles_time"));
}

void Window::applyNotificationAction(const EsWindowNotificationAction* action)
{
	switch (action->kind)
	{
	case ES_WINDOW_NOTIFICATION_PAUSE_POWER:
		PowerSaver::pause();
		break;
	case ES_WINDOW_NOTIFICATION_RESUME_POWER:
		PowerSaver::resume();
		break;
	case ES_WINDOW_NOTIFICATION_CREATE_POPUP:
	{
		std::string message = Utils::RustText::text(action->message);
		LOG(LogDebug) << "Notification message :" << message.c_str();

		const auto align = action->corner ? GuiInfoPopup::Align::RIGHT : GuiInfoPopup::Align::CENTER;
		auto* infoPopup = new GuiInfoPopup(this, std::move(message), action->duration, align);
		mNotificationPopups.emplace(action->id, infoPopup);
		break;
	}
	case ES_WINDOW_NOTIFICATION_REMOVE_POPUP:
	{
		auto it = mNotificationPopups.find(action->id);
		if (it != mNotificationPopups.end())
		{
			delete it->second;
			mNotificationPopups.erase(it);
		}
		break;
	}
	case ES_WINDOW_NOTIFICATION_LAYOUT_POPUPS:
		layoutNotificationPopups();
		break;
	case ES_WINDOW_NOTIFICATION_REMOVE_ASYNC:
	{
		auto it = mAsyncNotificationComponent.find(action->id);
		if (it != mAsyncNotificationComponent.end())
		{
			delete it->second;
			mAsyncNotificationComponent.erase(it);
		}
		break;
	}
	case ES_WINDOW_NOTIFICATION_RESET_SONG_TITLE_CHANGED:
		AudioManager::getInstance()->resetSongNameChangedFlag();
		break;
	}
}

void Window::processNotificationMessages()
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};

	es_window_notifications_process_messages(mWindowNotifications, this, emit);
}

void Window::stopNotificationPopups()
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};

	es_window_notifications_stop_popups(mWindowNotifications, this, emit);
}

void Window::updateNotificationPopups(int deltaTime)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};
	auto update = [](void* context, size_t id, int32_t time) -> EsNotificationLook
	{
		Window* window = static_cast<Window*>(context);
		auto it = window->mNotificationPopups.find(id);
		if (it == window->mNotificationPopups.end())
			return { false, 0, 1.0f };

		it->second->update(time);
		return it->second->look();
	};

	es_window_notifications_update_popups(mWindowNotifications, this, deltaTime, emit, update);
}

void Window::layoutNotificationPopups()
{
	std::vector<EsMessage> messages;
	messages.reserve(mNotificationPopups.size());
	for (auto& entry : mNotificationPopups)
	{
		GuiInfoPopup* popup = entry.second;
		messages.push_back({ popup->getSize().y(), popup->look().gone, popup->getAlign() == GuiInfoPopup::Align::RIGHT });
	}

	std::vector<float> places(messages.size());
	es_message_places(Renderer::getScreenHeight() * 0.02f, { messages.data(), messages.size() }, places.data());

	size_t i = 0;
	for (auto& entry : mNotificationPopups)
		entry.second->setPosition(entry.second->getPosition().x(), places[i++], 0);
}

void Window::processSongTitleNotifications()
{
	const bool songNameChanged = AudioManager::getInstance()->songNameChanged();
	const bool titlesEnabled = Settings::getInstance()->getBool("audio.display_titles");
	const std::string songName = songNameChanged && titlesEnabled ? AudioManager::getInstance()->getSongName() : std::string();

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};

	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);
	es_window_notifications_process_song_titles(mWindowNotifications, songNameChanged, titlesEnabled, Utils::RustText::view(songName),
	    Settings::getInstance()->getInt("audio.display_titles_time"), this, emit);
}

AsyncNotificationComponent* Window::createAsyncNotificationComponent(bool actionLine)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};

	AsyncNotificationComponent* pc = new AsyncNotificationComponent(this, actionLine);
	const size_t id = es_window_notifications_add_async(mWindowNotifications, this, emit);
	mAsyncNotificationComponent.emplace(id, pc);

	return pc;
}

void Window::renderAsyncNotifications(const Transform4x4f& trans)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	std::vector<EsProgressBox> boxes;
	boxes.reserve(mAsyncNotificationComponent.size());
	for (auto& entry : mAsyncNotificationComponent)
	{
		AsyncNotificationComponent* child = entry.second;
		boxes.push_back({ { child->getSize().x(), child->getSize().y() }, child->progress().look.gone, child->progress().isClosing });
	}

	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const int32_t corner[2] = { (int)trans.translation()[0], (int)trans.translation()[1] };
	std::vector<EsProgressPlace> places(boxes.size());
	es_progress_places(screen, corner, { boxes.data(), boxes.size() }, places.data());

	size_t i = 0;
	for (auto& entry : mAsyncNotificationComponent)
	{
		AsyncNotificationComponent* child = entry.second;
		const auto& [position, clip, hasClip] = places[i++];
		if (hasClip)
			Renderer::pushClipRect(Vector2i(clip[0], clip[1]), Vector2i(clip[2], clip[3]));

		child->setPosition(position[0], position[1], 0);
		child->render(trans);

		if (hasClip)
			Renderer::popClipRect();
	}
}

void Window::updateAsyncNotifications(int deltaTime)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	auto emit = [](void* context, const EsWindowNotificationAction* action)
	{
		static_cast<Window*>(context)->applyNotificationAction(action);
	};
	auto update = [](void* context, size_t id, int32_t time) -> bool
	{
		Window* window = static_cast<Window*>(context);
		auto it = window->mAsyncNotificationComponent.find(id);
		if (it == window->mAsyncNotificationComponent.end())
			return false;

		it->second->update(time);
		return it->second->progress().look.isRunning;
	};

	es_window_notifications_update_async(mWindowNotifications, this, deltaTime, emit, update);
}
