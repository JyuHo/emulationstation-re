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

	if (duration <= 0)
	{
		duration = Settings::getInstance()->getInt("audio.display_titles_time");
		if (duration <= 2 || duration > 120)
			duration = 10;

		duration *= 1000;
	}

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

		if (!mNotificationPopups[i]->isRunning())
		{
			delete mNotificationPopups[i];

			auto it = mNotificationPopups.begin();
			std::advance(it, i);
			mNotificationPopups.erase(it);

			changed = true;
		}
		else if (mNotificationPopups[i]->getFadeOut() != 0)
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
	float top = Renderer::getScreenHeight() * 0.02f;
	int paddingY = (int)top;

	// the centered popups and the corner ones are two separate stacks
	float centerY = top;
	float cornerY = top;

	for (auto popup : mNotificationPopups)
	{
		float& posY = popup->getAlign() == GuiInfoPopup::Align::RIGHT ? cornerY : centerY;

		float fadingOut = popup->getFadeOut();
		if (fadingOut != 0)
		{
			// cubic ease in
			fadingOut = fadingOut - 1;
			fadingOut = Math::lerp(0, 1, fadingOut * fadingOut * fadingOut + 1);

			posY -= (popup->getSize().y() + paddingY) * fadingOut;
		}

		popup->setPosition(popup->getPosition().x(), posY, 0);
		posY += popup->getSize().y() + paddingY;
	}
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

#define PADDING_H (Renderer::getScreenWidth() * 0.01)

	float posY = Renderer::getScreenHeight() * 0.02f;

	bool first = true;
	for (auto child : mAsyncNotificationComponent)
	{
		float posX = Renderer::getScreenWidth() * 0.99f - child->getSize().x();

		float offset = child->getSize().y() + PADDING_H;

		float fadingOut = child->getFading();
		if (fadingOut != 0)
		{
			// cubic ease in
			fadingOut = fadingOut - 1;
			fadingOut = Math::lerp(0, 1, fadingOut * fadingOut * fadingOut + 1);

			if (child->isClosing())
			{
				child->setPosition(posX, posY - (offset * fadingOut), 0);
				offset = offset - (offset * fadingOut);

				auto sz = child->getSize();
				Renderer::pushClipRect(Vector2i(
				                           (int)trans.translation()[0] + posX - PADDING_H,
				                           (int)trans.translation()[1] + (first ? 0 : posY)),
				    Vector2i(
				        (int)sz.x() + 2 * PADDING_H,
				        (int)sz.y() + (first ? posY : 0)));
			}
			else
				child->setPosition(posX + (child->getSize().x() * (1.0 - fadingOut)), posY, 0);
		}
		else
			child->setPosition(posX, posY, 0);

		child->render(trans);

		if (fadingOut != 0 && child->isClosing())
			Renderer::popClipRect();

		posY += offset;
		first = false;
	}
}

void Window::updateAsyncNotifications(int deltaTime)
{
	std::unique_lock<std::mutex> lock(mNotificationMessagesLock);

	bool changed = false;

	for (int i = mAsyncNotificationComponent.size() - 1; i >= 0; i--)
	{
		mAsyncNotificationComponent[i]->update(deltaTime);

		if (!mAsyncNotificationComponent[i]->isRunning())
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
