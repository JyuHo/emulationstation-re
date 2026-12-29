// Screensaver state machine: the states, the next update timeout, the update of the fade and the
// video swap, and the render of the black, image or video layer. The logic is in
// rust/es-utils/src/screensaver; this file keeps the window objects and applies what Rust decides.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "FileData.h"
#include "ScreenSaverHost.h"
#include "components/VideoComponent.h"
#include "es_rust_screensaver.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <cstdint>
#include <cstdio>
#include <string>

SystemScreenSaver::SystemScreenSaver(Window* window)
    : mWindow(window),
      mState(es_saver_new())
{
	mWindow->setScreenSaver(this);
	std::string path = getTitleFolder();
	if (!Utils::FileSystem::exists(path))
		Utils::FileSystem::createDirectory(path);
}

SystemScreenSaver::~SystemScreenSaver()
{
	// Delete subtitle file, if existing
	remove(getTitlePath().c_str());
	es_saver_free(mState);
}

bool SystemScreenSaver::allowSleep()
{
	return es_saver_allow_sleep(mState);
}

bool SystemScreenSaver::isScreenSaverActive()
{
	return es_saver_is_active(mState);
}

int SystemScreenSaver::getNextUpdateTimeout()
{
	return es_saver_next_update_timeout(mState, screenSaverHost());
}

// The render is layered: a black rectangle hides ES, the media fades over it, and the dim behavior
// uses a translucent rectangle instead of a black one. While a previous image fades out it is drawn
// under the new one, so a slideshow change does not flash the empty screen.
void SystemScreenSaver::renderScreenSaver()
{
	const Transform4x4f transform = Transform4x4f::Identity();

	EsSaverRender plan = {};
	const bool imageHasImage = mImageScreensaver != nullptr && mImageScreensaver->hasImage();
	es_saver_render(mState, screenSaverHost(), imageHasImage, &plan);

	switch (static_cast<EsSaverRenderKind>(plan.kind))
	{
	case ES_SAVER_RENDER_VIDEO:
	{
		// Render black background
		Renderer::setMatrix(Transform4x4f::Identity());
		Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000FF, 0x000000FF);

		// Only render the video if the state requires it
		if (plan.drawVideo && mVideoScreensaver != nullptr)
		{
			const unsigned int opacity = plan.videoOpacity;
			mVideoScreensaver->setOpacity(opacity);
			mVideoScreensaver->render(transform);
		}
		break;
	}
	case ES_SAVER_RENDER_IMAGE:
	{
		// Render black background
		Renderer::setMatrix(transform);
		Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x000000FF);

		if (plan.drawFadingImage && mFadingImageScreensaver != nullptr)
			mFadingImageScreensaver->render(transform);

		// Only render the image if the state requires it
		if (plan.drawImage && mImageScreensaver != nullptr)
		{
			const unsigned int opacity = plan.imageRectColor;
			Renderer::setMatrix(transform);
			Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000000 | opacity);
			mImageScreensaver->setOpacity(plan.imageOpacity);
			mImageScreensaver->render(transform);
		}
		break;
	}
	case ES_SAVER_RENDER_STATIC:
	{
		Renderer::setMatrix(Transform4x4f::Identity());
		const unsigned char color = static_cast<unsigned char>(plan.staticColor);
		Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), color, color);
		break;
	}
	default:
		break;
	}
}

void SystemScreenSaver::update(int deltaTime)
{
	EsSaverUpdate result = {};
	std::string path;
	es_saver_update(mState, deltaTime, screenSaverHost(), &result, &path, Utils::RustText::append);

	if (result.hasStart)
		applyStart(result.start, path);

	if (result.clearFading)
		mFadingImageScreensaver = nullptr;

	// If we have a loaded video then update it
	if (mVideoScreensaver)
		mVideoScreensaver->update(deltaTime);

	if (mImageScreensaver)
		mImageScreensaver->update(deltaTime);
}

void SystemScreenSaver::nextVideo()
{
	EsSaverStart start = {};
	std::string path;
	es_saver_next_video(mState, screenSaverHost(), &start, &path, Utils::RustText::append);
	applyStart(start, path);
}

FileData* SystemScreenSaver::getCurrentGame()
{
	return reinterpret_cast<FileData*>(static_cast<uintptr_t>(es_saver_current_game(mState)));
}

void SystemScreenSaver::launchGame()
{
	FileData* game = getCurrentGame();
	if (game == nullptr)
		return;

	// launching Game
	auto view = ViewController::get()->getGameListView(game->getSystem(), false);
	if (view != nullptr)
		view->setCursor(game);

	switch (es_saver_launch_decision(mState, screenSaverHost()))
	{
	case ES_SAVER_LAUNCH_GAME:
		game->launchGame(mWindow);
		break;
	case ES_SAVER_LAUNCH_GAME_LIST:
		ViewController::get()->goToGameList(game->getSystem());
		break;
	default:
		break;
	}
}
