// Video screensaver: one video played over the black background, with the game labels fading in at
// the start and out before the video ends, and the next video requested when it ends. The fade and
// the subtitles are in rust/es-utils/src/screensaver/view.rs.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "ScreenSaverHost.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoVlcComponent.h"
#include "es_rust_screensaver.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

#include <string>

VideoScreenSaver::VideoScreenSaver(Window* window, SystemScreenSaver* systemScreenSaver)
    : GameScreenSaverBase(window)
{
	mSystemScreenSaver = systemScreenSaver;
	mVideo = nullptr;
}

VideoScreenSaver::~VideoScreenSaver()
{
	if (mVideo != nullptr)
		delete mVideo;
}

void VideoScreenSaver::setVideo(const std::string path)   // NOLINT(performance-unnecessary-value-param)
{
	EsSaverMediaPlan plan = {};
	es_game_saver_video_set(mState, screenSaverHost(), &plan);

	if (mVideo == nullptr)
	{
		mVideo = new VideoVlcComponent(mWindow);

		mVideo->setRoundCorners(0);
		mVideo->topWindow(true);
		mVideo->setOrigin(0.5f, 0.5f);

		mVideo->setPosition(plan.x, plan.y);

		if (plan.stretch)
			mVideo->setMinSize(plan.width, plan.height);
		else
			mVideo->setMaxSize(plan.width, plan.height);

		mVideo->setVideo(path);
		mVideo->setScreensaverMode(true);
		mVideo->onShow();

		if (mSystemScreenSaver != nullptr)
		{
			mVideo->setOnVideoEnded([this]()
			    {
				SystemScreenSaver* ss = mSystemScreenSaver;
				mWindow->postToUiThread([ss]() { ss->nextVideo(); });
				return false; });
		}
	}

	mVideo->setVideo(path);
}

// The video is drawn inside the viewport; the game labels only appear for the "start & end" game
// info setting, where mFade rises at the start and falls before the video ends. The decoration,
// date and time stay visible for the whole video.
void VideoScreenSaver::render(const Transform4x4f& transform)
{
	EsSaverGameRender plan = {};
	es_game_saver_video_render(mState, screenSaverHost(), &plan);

	if (mVideo)
	{
		mVideo->setOpacity(es_game_saver_opacity(mState));

		Renderer::pushClipRect(Vector2i(plan.viewportX, plan.viewportY), Vector2i(plan.viewportWidth, plan.viewportHeight));
		mVideo->render(transform);
		Renderer::popClipRect();
	}

	if (plan.showMarquee && mMarquee)
	{
		mMarquee->setOpacity(plan.marqueeOpacity);
		mMarquee->render(transform);
	}
	else if (plan.showGameLabel && mLabelGame)
	{
		mLabelGame->setOpacity(plan.gameLabelOpacity);
		mLabelGame->render(transform);
	}

	if (plan.showSystemLabel && mLabelSystem)
	{
		mLabelSystem->setOpacity(plan.systemLabelOpacity);
		mLabelSystem->render(transform);
	}

	if (plan.showDecoration && mDecoration)
	{
		mDecoration->setOpacity(plan.decorationOpacity);
		mDecoration->render(transform);
	}

	if (plan.showDate && mLabelDate)
	{
		mLabelDate->setOpacity(plan.dateOpacity);
		mLabelDate->render(transform);
	}

	if (plan.showTime && mLabelTime)
	{
		mLabelTime->setOpacity(plan.timeOpacity);
		mLabelTime->render(transform);
	}

	if (plan.debugRect)
		Renderer::drawRect(plan.viewportX, plan.viewportY, plan.viewportWidth, plan.viewportHeight, plan.debugColor, plan.debugColor);
}

void VideoScreenSaver::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	std::string date;
	std::string time;
	const bool hasVideo = mVideo != nullptr;
	if (es_game_saver_video_update(mState, deltaTime, hasVideo, screenSaverHost(), &date, Utils::RustText::append, &time, Utils::RustText::append))
	{
		if (mLabelDate)
			mLabelDate->setText(date);

		if (mLabelTime)
			mLabelTime->setText(time);
	}

	if (mVideo)
		mVideo->update(deltaTime);
}
