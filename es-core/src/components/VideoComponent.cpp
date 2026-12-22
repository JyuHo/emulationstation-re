#include "components/VideoComponent.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include <SDL3/SDL_timer.h>

#include <utility>
#include "LocaleES.h"
#include "Paths.h"

// Video theme element: owns playback state and the snapshot fallback. Drawing
// is in VideoComponentRender.cpp, theme parsing in VideoComponentTheme.cpp and
// the delayed-start/loop state machine in VideoComponentPlayback.cpp.

#define FADE_TIME_MS 400

std::string getTitlePath()
{
	std::string titleFolder = getTitleFolder();
	return titleFolder + "subtitle.srt";
}

std::string getTitleFolder()
{
	return Paths::getRuntimePath() + "/";
}

void writeSubtitle(const char* gameName, const char* systemName, bool always)
{
	FILE* file = fopen(getTitlePath().c_str(), "w");
	if (file)
	{
		int end = (int)(Settings::getInstance()->getInt("ScreenSaverSwapVideoTimeout") / (1000));
		if (always)
			fprintf(file, "1\n00:00:01,000 --> 00:00:%d,000\n", end);
		else
			fprintf(file, "1\n00:00:01,000 --> 00:00:08,000\n");

		fprintf(file, "%s\n", gameName);
		fprintf(file, "<i>%s</i>\n\n", systemName);

		if (!always && end > 12)
			fprintf(file, "2\n00:00:%d,000 --> 00:00:%d,000\n%s\n<i>%s</i>\n", end - 4, end, gameName, systemName);

		fflush(file);
		fclose(file);
		file = NULL;
	}
}

void VideoComponent::setScreensaverMode(bool isScreensaver)
{
	mScreensaverMode = isScreensaver;
}

VideoComponent::VideoComponent(Window* window)
    : GuiComponent(window),
      mVideoWidth(0),
      mVideoHeight(0),
      mTargetSize(0, 0),
      mStaticImage(window, !Settings::AllImagesAsync()),
      mPlayAudio(true),
      mStartDelayed(false),
      mIsPlaying(false),
      mScreensaverActive(false),
      mScreensaverMode(false),
      mTargetIsMax(false),
      mTargetIsMin(false),
      mIsTopWindow(true),
      mEnabled(true)
{
	mScaleOrigin = Vector2f::Zero();

	setTag("video");
	mVideoEnded = nullptr;
	mRoundCorners = 0.0f;
	mFadeIn = 0.0f;
	mIsWaitingForVideoToStart = false;

	mStaticImage.setAllowFading(false);

	// Setup the default configuration
	mConfig.showSnapshotDelay = false;
	mConfig.showSnapshotNoVideo = false;
	mConfig.snapshotSource = IMAGE;
	mConfig.startDelay = 0;
	mConfig.scaleSnapshot = true;

	if (mWindow->getGuiStackSize() > 1)
		topWindow(false);
}

VideoComponent::~VideoComponent()
{
	// Stop any currently running video
	stopVideo();
	// Delete subtitle file, if existing
	remove(getTitlePath().c_str());
}

void VideoComponent::onOriginChanged()
{
	GuiComponent::onOriginChanged();
	mStaticImage.setOrigin(mOrigin);
}

void VideoComponent::onPositionChanged()
{
	GuiComponent::onPositionChanged();
	mStaticImage.setPosition(mPosition);
}

void VideoComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	mStaticImage.onSizeChanged();
}

bool VideoComponent::setVideo(const std::string& path, bool checkFileExists)
{
	if (path == mVideoPath)
		return !path.empty();

	// Convert the path into a generic format
	std::string fullPath = Utils::FileSystem::getCanonicalPath(path);

	// Check that it's changed
	if (fullPath == mVideoPath)
		return !path.empty();

	// Store the path
	mVideoPath = fullPath;
	mStartDelayed = false;

	// If the file exists then set the new video
	if (!fullPath.empty() && (!checkFileExists || ResourceManager::getInstance()->fileExists(fullPath)))
	{
		// Return true to show that we are going to attempt to play a video
		return true;
	}
	// Return false to show that no video will be displayed
	return false;
}

void VideoComponent::setImage(const std::string& path, bool tile, const MaxSizeInfo& maxSize)
{
	// Check that the image has changed
	if (!path.empty() && path == mStaticImagePath)
		return;

	// With fading allowed, ImageComponent does not show its loading texture while the image
	// loads: when the default image was loaded first, it briefly showed the cartridge.
	mStaticImage.setAllowFading(true);
	mStaticImage.setImage(path, tile, maxSize);
	mStaticImage.setAllowFading(false);
	mFadeIn = 0.0f;
	mStaticImagePath = path;
}

void VideoComponent::setDefaultVideo()
{
	setVideo(mConfig.defaultVideoPath);
}

//  Scale the opacity
void VideoComponent::onOpacityChanged()
{
	// if (!hasStoryBoard() && !mStaticImage.hasStoryBoard("snapshot"))
	//	mStaticImage.setOpacity(opacity);
}

void VideoComponent::setScale(float scale)
{
	GuiComponent::setScale(scale);

	if (!hasStoryBoard() && !mStaticImage.hasStoryBoard("snapshot"))
		mStaticImage.setScale(scale);
}

std::vector<HelpPrompt> VideoComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> ret;
	ret.push_back(HelpPrompt(BUTTON_BACK, _("SELECT")));
	return ret;
}

void VideoComponent::onShow()
{
	if (!isShowing() && mPlaylist != nullptr && !mVideoPath.empty() && mPlaylist->getRotateOnShow())
	{
		auto video = mPlaylist->getNextItem();
		if (!video.empty())
			mVideoPath = video;
	}

	GuiComponent::onShow();
	manageState();
}

void VideoComponent::onHide()
{
	GuiComponent::onHide();
	manageState();
}

void VideoComponent::onScreenSaverActivate()
{
	mScreensaverActive = true;
	manageState();
}

void VideoComponent::onScreenSaverDeactivate()
{
	mScreensaverActive = false;
	manageState();
}

void VideoComponent::topWindow(bool isTop)
{
	mIsTopWindow = isTop;
	manageState();
}

void VideoComponent::setPlaylist(std::shared_ptr<IPlaylist> playList)
{
	mPlaylist = std::move(playList);
	if (mPlaylist == nullptr)
		return;

	auto video = mPlaylist->getNextItem();
	if (!video.empty())
		setVideo(video);
	else if (!mConfig.defaultVideoPath.empty())
		setVideo(mConfig.defaultVideoPath);
}

void VideoComponent::setRoundCorners(float value)
{
	mRoundCorners = value;
	mStaticImage.setRoundCorners(value);
}

ThemeData::ThemeElement::Property VideoComponent::getProperty(const std::string name)
{
	if (name == "path")
		return mVideoPath;

	if (name == "enabled")
		return mEnabled;

	return GuiComponent::getProperty(name);
}

void VideoComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (hasStoryBoard() && !mStaticImage.hasStoryBoard("snapshot"))
	{
		if (name == "offset" || name == "offsetX" || name == "offsetY" || name == "scale")
			mStaticImage.setProperty(name, value);
	}

	if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "path")
	{
		if (Utils::FileSystem::exists(value.s))
			setVideo(value.s, false);
		else
			setVideo(mConfig.defaultVideoPath);

		mThemedPath = mVideoPath;
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Bool && name == "enabled")
	{
		mEnabled = value.b;

		if (!mEnabled)
		{
			mVideoPath = "";
			mPlayingVideoPath = "";
			mStartDelayed = false;
			mIsWaitingForVideoToStart = false;

			stopVideo();
		}
		else
		{
			mVideoPath = "";
			mPlayingVideoPath = "";
			mStartDelayed = false;
			mIsWaitingForVideoToStart = false;

			setVideo(mThemedPath, false);
		}
	}
	else
		GuiComponent::setProperty(name, value);
}

void VideoComponent::setClipRect(const Vector4f& vec)
{
	GuiComponent::setClipRect(vec);
	mStaticImage.setClipRect(vec);
}

bool VideoComponent::showSnapshots()
{
	return mConfig.showSnapshotNoVideo || (mConfig.showSnapshotDelay && mConfig.startDelay);
}

void VideoComponent::recalcLayout()
{
	if (mExtraType != ExtraType::EXTRACHILDREN || !getParent())
		return;

	Vector4f clientRectangle = getParent()->getClientRect();
	Vector2f newPos = mSourceBounds.xy() * clientRectangle.zw() + clientRectangle.xy();
	Vector2f newSize = mSourceBounds.zw() * clientRectangle.zw();

	if (mPosition.v2() != newPos)
		setPosition(newPos.x(), newPos.y());

	if (mSize != newSize)
	{
		if (mTargetIsMax)
			setMaxSize(newSize);
		else if (mTargetIsMin)
			setMinSize(newSize);
		else
			setResize(newSize);
	}
}
