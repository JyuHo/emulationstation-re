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
#include "utils/RustText.h"
#include "es_rust_core_grid_image.h"

// Video theme element: owns playback state and the snapshot fallback. Drawing
// is in VideoComponentRender.cpp, theme parsing in VideoComponentTheme.cpp and
// the delayed-start/loop state machine in VideoComponentPlayback.cpp.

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
	if (file == nullptr)
		return;

	std::string text;
	const int end = Settings::getInstance()->getInt("ScreenSaverSwapVideoTimeout") / 1000;
	es_video_subtitles(Utils::RustText::view(gameName), Utils::RustText::view(systemName), end, always, &text, Utils::RustText::append);
	fwrite(text.data(), 1, text.size(), file);
	fclose(file);
}

void VideoComponent::setScreensaverMode(bool isScreensaver)
{
	mScreensaverMode = isScreensaver;
}

VideoComponent::VideoComponent(Window* window)
    : RustThemeComponent(window),
      mVideoWidth(0),
      mVideoHeight(0),
      mFilm(es_film_init(state())),
      mStaticImage(window, !Settings::AllImagesAsync()),
      mPlayAudio(true),
      mScreensaverActive(false),
      mScreensaverMode(false),
      mIsTopWindow(true),
      mEnabled(true)
{
	mScaleOrigin = Vector2f::Zero();

	setTag("video");
	mVideoEnded = nullptr;
	mStaticImage.setAllowFading(false);

	// Setup the default configuration
	const EsVideoConfig config = es_core_video_default_config();
	mConfig.showSnapshotDelay = config.showSnapshotDelay;
	mConfig.showSnapshotNoVideo = config.showSnapshotNoVideo;
	mConfig.snapshotSource = static_cast<ImageSource>(config.snapshotSource);
	mConfig.startDelay = config.startDelay;
	mConfig.scaleSnapshot = config.scaleSnapshot;

	if (!es_core_video_starts_top_window(static_cast<uint32_t>(mWindow->getGuiStackSize())))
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
	mFilm->playback.isDelayed = false;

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

	// fading keeps ImageComponent from showing its loading texture (the cartridge)
	mStaticImage.setAllowFading(true);
	mStaticImage.setImage(path, tile, maxSize);
	mStaticImage.setAllowFading(false);
	mFilm->playback.fade = 0.0f;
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
	mFilm->roundCorners = value;
	mStaticImage.setRoundCorners(value);
}

ThemeData::ThemeElement::Property VideoComponent::getProperty(const std::string name)
{
	if (name == "path")
		return mVideoPath;

	if (name == "enabled")
		return mEnabled;

	return RustThemeComponent::getProperty(name);
}

void VideoComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	const bool hasBoard = hasStoryBoard();
	const bool hasSnapshotBoard = hasBoard && mStaticImage.hasStoryBoard("snapshot");
	const EsVideoPropertyPlan plan = es_core_video_property_plan(hasBoard, hasSnapshotBoard, static_cast<uint8_t>(value.type), Utils::RustText::view(name));
	if (plan.forwardSnapshot)
		mStaticImage.setProperty(name, value);

	if (plan.action == ES_VIDEO_PROPERTY_PATH)
	{
		const bool exists = Utils::FileSystem::exists(value.s);
		std::string chosen;
		es_core_video_property_path(Utils::RustText::view(value.s), exists, Utils::RustText::view(mConfig.defaultVideoPath), &chosen, Utils::RustText::append);
		setVideo(chosen, false);
		mThemedPath = mVideoPath;
	}
	else if (plan.action == ES_VIDEO_PROPERTY_ENABLED)
	{
		mEnabled = value.b;

		mVideoPath = "";
		mPlayingVideoPath = "";
		if (es_core_video_set_enabled(&mFilm->playback, value.b) == ES_VIDEO_ENABLED_STOP)
			stopVideo();
		else
			setVideo(mThemedPath, false);
	}
	else
		RustThemeComponent::setProperty(name, value);
}

void VideoComponent::setClipRect(const Vector4f& vec)
{
	GuiComponent::setClipRect(vec);
	mStaticImage.setClipRect(vec);
}

bool VideoComponent::showSnapshots()
{
	return es_video_show_snapshots(mConfig.showSnapshotNoVideo, mConfig.showSnapshotDelay, mConfig.startDelay);
}

void VideoComponent::recalcLayout()
{
	Vector2f newPos;
	Vector2f newSize;
	if (!getLayout(newPos, newSize))
		return;

	if (mPosition.v2() != newPos)
		setPosition(newPos.x(), newPos.y());

	if (mSize != newSize)
	{
		if (mFilm->isMax)
			setMaxSize(newSize);
		else if (mFilm->isMin)
			setMinSize(newSize);
		else
			setResize(newSize);
	}
}
