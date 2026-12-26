#include "Window.h"

#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include <algorithm>
#include <iomanip>
#include "guis/GuiInfoPopup.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "AudioManager.h"
#include <SDL3/SDL_events.h>
#include "ThemeData.h"
#include <mutex>
#include "components/AsyncNotificationComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "guis/GuiMsgBox.h"
#include "components/VolumeInfoComponent.h"
#include "Splash.h"
#include "PowerSaver.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "es_rust_notifications.h"
#include "utils/StringUtil.h"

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

	duration = es_message_duration(duration, Settings::getInstance()->getInt("audio.display_titles_time"));

	NotificationMessage msg;
	msg.first = message;
	msg.second = duration;
	msg.corner = corner;
	mNotificationMessages.push_back(msg);
}

void Window::processNotificationMessages()
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	if (mNotificationMessages.empty())
		return;

	NotificationMessage msg = mNotificationMessages.back();
	mNotificationMessages.pop_back();

	LOG(LogDebug) << "Notification message :" << msg.first.c_str();

	if (mNotificationPopups.size() == 0)
		PowerSaver::pause();

	auto infoPopup = new GuiInfoPopup(this, msg.first, msg.second, msg.corner ? GuiInfoPopup::Align::RIGHT : GuiInfoPopup::Align::CENTER);
	mNotificationPopups.push_back(infoPopup);

	layoutNotificationPopups();
}

void Window::stopNotificationPopups()
{
	if (mNotificationPopups.size() == 0)
		return;

	for (auto ip : mNotificationPopups)
		delete ip;

	mNotificationPopups.clear();
	PowerSaver::resume();
}

void Window::updateNotificationPopups(int deltaTime)
{
	bool changed = false;

	for (int i = mNotificationPopups.size() - 1; i >= 0; i--)
	{
		mNotificationPopups[i]->update(deltaTime);

		if (!mNotificationPopups[i]->look().isRunning)
		{
			delete mNotificationPopups[i];

			auto it = mNotificationPopups.begin();
			std::advance(it, i);
			mNotificationPopups.erase(it);

			changed = true;
		}
		else if (mNotificationPopups[i]->look().gone != 0)
			changed = true;
	}

	if (changed)
	{
		if (mNotificationPopups.size() == 0)
			PowerSaver::resume();
		else
			layoutNotificationPopups();
	}
}

void Window::layoutNotificationPopups()
{
	std::vector<EsMessage> messages;
	for (auto popup : mNotificationPopups)
		messages.push_back({ popup->getSize().y(), popup->look().gone, popup->getAlign() == GuiInfoPopup::Align::RIGHT });

	std::vector<float> places(messages.size());
	es_message_places(Renderer::getScreenHeight() * 0.02f, { messages.data(), messages.size() }, places.data());

	for (size_t i = 0; i < places.size(); i++)
		mNotificationPopups[i]->setPosition(mNotificationPopups[i]->getPosition().x(), places[i], 0);
}

void Window::processSongTitleNotifications()
{
	if (AudioManager::getInstance()->songNameChanged())
	{
		if (Settings::getInstance()->getBool("audio.display_titles"))
		{
			std::string songName = AudioManager::getInstance()->getSongName();
			if (!songName.empty())
			{
				std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

				for (int i = mNotificationPopups.size() - 1; i >= 0; i--)
				{
					if (mNotificationPopups[i]->getMessage().find(_U("\uF028")) != std::string::npos)
					{
						delete mNotificationPopups[i];

						auto it = mNotificationPopups.begin();
						std::advance(it, i);
						mNotificationPopups.erase(it);
					}
				}

				lock.unlock();
				displayNotificationMessage(_U("\uF028  ") + songName);   // _("Now playing: ") +
			}
		}

		AudioManager::getInstance()->resetSongNameChangedFlag();
	}
}

AsyncNotificationComponent* Window::createAsyncNotificationComponent(bool actionLine)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	AsyncNotificationComponent* pc = new AsyncNotificationComponent(this, actionLine);
	mAsyncNotificationComponent.push_back(pc);

	if (mAsyncNotificationComponent.size() == 1)
		PowerSaver::pause();

	return pc;
}

void Window::renderAsyncNotifications(const Transform4x4f& trans)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	std::vector<EsProgressBox> boxes;
	for (auto child : mAsyncNotificationComponent)
		boxes.push_back({ { child->getSize().x(), child->getSize().y() }, child->progress().look.gone, child->progress().isClosing });

	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const int32_t corner[2] = { (int)trans.translation()[0], (int)trans.translation()[1] };
	std::vector<EsProgressPlace> places(boxes.size());
	es_progress_places(screen, corner, { boxes.data(), boxes.size() }, places.data());

	for (size_t i = 0; i < places.size(); i++)
	{
		const auto& [position, clip, hasClip] = places[i];
		if (hasClip)
			Renderer::pushClipRect(Vector2i(clip[0], clip[1]), Vector2i(clip[2], clip[3]));

		mAsyncNotificationComponent[i]->setPosition(position[0], position[1], 0);
		mAsyncNotificationComponent[i]->render(trans);

		if (hasClip)
			Renderer::popClipRect();
	}
}

void Window::updateAsyncNotifications(int deltaTime)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	bool changed = false;

	for (int i = mAsyncNotificationComponent.size() - 1; i >= 0; i--)
	{
		mAsyncNotificationComponent[i]->update(deltaTime);

		if (!mAsyncNotificationComponent[i]->progress().look.isRunning)
		{
			delete mAsyncNotificationComponent[i];

			auto it = mAsyncNotificationComponent.begin();
			std::advance(it, i);
			mAsyncNotificationComponent.erase(it);

			changed = true;
		}
	}

	if (changed && mAsyncNotificationComponent.size() == 0)
		PowerSaver::resume();
}
