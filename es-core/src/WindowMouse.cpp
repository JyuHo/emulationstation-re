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

std::vector<GuiComponent*> Window::hitTest(int x, int y)
{
	GuiComponent* gui = peekGui();
	if (!gui)
		return std::vector<GuiComponent*>();

	auto trans = Transform4x4f::Identity();

	std::vector<GuiComponent*> ret;

	gui->hitTest(x, y, trans, &ret);

	if (mClock && mClock->isVisible())
		mClock->hitTest(x, y, trans, &ret);

	if (mHelp && mHelp->isVisible())
		mHelp->hitTest(x, y, trans, &ret);

	return ret;
}

void Window::processMouseWheel(int delta)
{
	GuiComponent* gui = peekGui();
	if (!gui)
		return;

	auto hits = hitTest(mLastMousePoint.x(), mLastMousePoint.y());

	if (mMouseCapture != nullptr)
	{
		mMouseCapture->onMouseWheel(delta);
		return;
	}
	else
	{
		std::reverse(hits.begin(), hits.end());

		for (auto hit : hits)
			if (hit->onMouseWheel(delta))
				break;

		hitTest(mLastMousePoint.x(), mLastMousePoint.y());
	}
}

void Window::processMouseMove(int x, int y, bool touchScreen)
{
	if (!touchScreen && (mLastShowCursor != -2 || x != 0 || y != 0))
	{
		SDL_ShowCursor();

		mLastShowCursor = 0;
	}

	auto point = Renderer::physicalScreenToRotatedScreen(x, y);

	mLastMousePoint.x() = point.x();
	mLastMousePoint.y() = point.y();

	GuiComponent* gui = peekGui();
	if (!gui)
		return;

	auto hits = hitTest(point.x(), point.y());

	if (mMouseCapture != nullptr)
	{
		mMouseCapture->onMouseMove(point.x(), point.y());
		return;
	}
	else
	{
		std::reverse(hits.begin(), hits.end());

		for (auto hit : hits)
			hit->onMouseMove(point.x(), point.y());
	}
}

bool Window::processMouseButton(int button, bool down, int x, int y)
{
	auto point = Renderer::physicalScreenToRotatedScreen(x, y);

	mLastMousePoint.x() = point.x();
	mLastMousePoint.y() = point.y();

	if (mMouseCapture != nullptr)
	{
		//	auto hits = hitTest(x, y);
		mMouseCapture->onMouseClick(button, down, point.x(), point.y());
		return true;
	}

	auto ctrls = hitTest(point.x(), point.y());
	std::reverse(ctrls.begin(), ctrls.end());

	for (auto ctrl : ctrls)
		if (ctrl->onMouseClick(button, down, point.x(), point.y()))
			return true;

	return false;
}
