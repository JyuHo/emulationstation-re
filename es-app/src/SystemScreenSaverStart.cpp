// Start and stop of the screensaver: the behavior setting chooses a video, a slideshow, a plain
// black or dim screen, or the suspend action; stopping restores the audio and tells the scripting
// listeners what the view is showing again. The decisions are in rust/es-utils/src/screensaver and
// the side effects go through ScreenSaverHost.cpp.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "ScreenSaverHost.h"
#include "components/ImageComponent.h"
#include "components/VideoVlcComponent.h"
#include "es_rust_screensaver.h"
#include "utils/RustText.h"

#include <string>

void SystemScreenSaver::startScreenSaver()
{
	EsSaverStart start = {};
	std::string path;
	es_saver_start(mState, screenSaverHost(), &start, &path, Utils::RustText::append);
	applyStart(start, path);
}

void SystemScreenSaver::stopScreenSaver()
{
	EsSaverStop stop = {};
	es_saver_stop(mState, screenSaverHost(), &stop);
	dropMedia(stop.fadingFromImage);
}

void SystemScreenSaver::applyStart(const EsSaverStart& start, const std::string& path)
{
	dropMedia(start.fadingFromImage);

	if (start.media == ES_SAVER_MEDIA_VIDEO)
	{
		mVideoScreensaver = std::make_shared<VideoScreenSaver>(mWindow, this);
		mVideoScreensaver->setGame(getCurrentGame());
		mVideoScreensaver->setVideo(path);
	}
	else if (start.media == ES_SAVER_MEDIA_IMAGE)
	{
		mImageScreensaver = std::make_shared<ImageScreenSaver>(mWindow);
		mImageScreensaver->setGame(getCurrentGame());
		mImageScreensaver->setImage(path);
	}

	if (start.cancelScreenSaver)
		mWindow->cancelScreenSaver();
}

void SystemScreenSaver::dropMedia(bool fadingFromImage)
{
	if (fadingFromImage)
		mFadingImageScreensaver = mImageScreensaver;
	else
		mFadingImageScreensaver = nullptr;

	mVideoScreensaver = nullptr;
	mImageScreensaver = nullptr;
}
