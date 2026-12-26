#pragma once
#ifndef ES_CORE_COMPONENTS_VIDEO_COMPONENT_H
#define ES_CORE_COMPONENTS_VIDEO_COMPONENT_H

// Video component: plays a video for a game or system and falls back to its
// snapshot while the clip starts, pauses or cannot be decoded. A concrete
// subclass implements the playback backend, while this class owns the theme
// configuration, the fade-in, the start delay and the screensaver rules shared
// by every backend. It can also show the static image on its own, which the
// gamelist uses when the video preview is disabled. setResize() and
// setMaxSize() are mutually exclusive sizing modes used by the layout to fit
// the media in the themed box, and getShownMedia() picks whichever of the two
// is currently on screen.

#include "es_rust_film.h"
#include "components/ImageComponent.h"
#include "components/ImageGridComponent.h"
#include "components/RustThemeComponent.h"
#include "GuiComponent.h"
#include "ImageIO.h"
#include <string>

class TextureResource;

std::string	getTitlePath();
std::string	getTitleFolder();
void writeSubtitle(const char* gameName, const char* systemName, bool always);
/*
enum ImageSource
{
	THUMBNAIL,
	IMAGE,
	MARQUEE
};
*/

// Its place, its colors and its drawing are written in Rust: rust/es-utils/src/film.rs
class VideoComponent : public RustThemeComponent
{
	// Structure that groups together the configuration of the video component
	struct Configuration
	{
		unsigned						startDelay;
		bool							showSnapshotNoVideo;
		bool							showSnapshotDelay;
		bool							scaleSnapshot;
		ImageSource						snapshotSource;
		std::string						defaultVideoPath;
	};

public:
	VideoComponent(Window* window);
	~VideoComponent() override;

	std::string getValue() const override 
	{ 
		if (mPlayingVideoPath.empty())
			return mPlayingVideoPath;

		return mVideoPath;		
	}

	std::string getThemeTypeName() override { return "video"; }

	// Loads the video at the given filepath
	bool setVideo(const std::string& path, bool checkFileExists = true);
	// Loads a static image that is displayed if the video cannot be played
	void setImage(const std::string& path, bool tile = false, const MaxSizeInfo& maxSize = MaxSizeInfo::Empty);
	const std::string& getImagePath() const
	{
		return mStaticImagePath;
	}   // the still image (snapshot)

	// Configures the component to show the default video
	void setDefaultVideo();

	// sets whether it's going to render in screensaver mode
	void setScreensaverMode(bool isScreensaver);

	void setStartDelay(int delay) { mConfig.startDelay = delay; }

	void onShow() override;
	void onHide() override;
	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;
	void topWindow(bool isTop) override;

	void onOriginChanged() override;
	void onSizeChanged() override;
	void onOpacityChanged() override;

	void setScale(float scale) override;

	void render(const Transform4x4f& parentTrans) override;
	void renderSnapshot(const Transform4x4f& parentTrans);

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

	void update(int deltaTime) override;

	// Resize the video to fit this size. If one axis is zero, scale that axis to maintain aspect ratio.
	// If both are non-zero, potentially break the aspect ratio.  If both are zero, no resizing.
	// Can be set before or after a video is loaded.
	// setMaxSize() and setResize() are mutually exclusive.
	virtual void setResize(float width, float height) = 0;
	inline void setResize(const Vector2f& size) { setResize(size.x(), size.y()); }

	// Resize the video to be as large as possible but fit within a box of this size.
	// Can be set before or after a video is loaded.
	// Never breaks the aspect ratio. setMaxSize() and setResize() are mutually exclusive.
	virtual void setMaxSize(float width, float height) = 0;
	inline void setMaxSize(const Vector2f& size) { setMaxSize(size.x(), size.y()); }

	virtual void setMinSize(float width, float height) = 0;
	inline void setMinSize(const Vector2f& size) { setMinSize(size.x(), size.y()); }

	Vector2f getVideoSize() { return Vector2f(mVideoWidth, mVideoHeight); }

	// the snapshot is shown until the video plays
	static GuiComponent* getShownMedia(GuiComponent* media)
	{
		auto video = dynamic_cast<VideoComponent*>(media);
		return video != nullptr && !video->mFilm->playback.isPlaying && video->mStaticImage.hasImage() ? &video->mStaticImage : media;
	}
	bool isPlaying() {
		return mFilm->playback.isPlaying;
	}

	bool isWaitingForVideoToStart() {
		return mFilm->playback.isWaiting;
	}

	virtual void onVideoStarted();

	const MaxSizeInfo getMaxSizeInfo()
	{
		const Vector2f target = getTargetSize();
		return MaxSizeInfo(target == Vector2f(0, 0) ? mSize : target, mFilm->isMax);
	};

	ImageSource getSnapshotSource() { return mConfig.snapshotSource; };
	void setSnapshotSource(ImageSource source) { mConfig.snapshotSource = source; };

	inline void setOnVideoEnded(const std::function<bool()>& callback) {
		mVideoEnded = callback;
	}

	float getRoundCorners()
	{
		return mFilm->roundCorners;
	}
	virtual void setRoundCorners(float value);
	
	bool isFading() {
		return mFilm->playback.isPlaying && mFilm->playback.fade < 1.0;
	}

	float getFade() 
	{
		if (!mFilm->playback.isPlaying)
			return 0;

		return mFilm->playback.fade;
	}

	std::string getVideoPath() 
	{ 
		if (mPlayingVideoPath.empty())
			return mPlayingVideoPath;

		return mVideoPath; 
	}

	void setPlaylist(std::shared_ptr<IPlaylist> playList);
	void onPositionChanged() override;

	bool getPlayAudio() { return mPlayAudio; }
	void setPlayAudio(bool value) { mPlayAudio = value; }

	ThemeData::ThemeElement::Property getProperty(const std::string name) override;
	void setProperty(const std::string name, const ThemeData::ThemeElement::Property& value) override;

	void setClipRect(const Vector4f& vec) override;

	Vector2f getTargetSize() const
	{
		return Vector2f(mFilm->target[0], mFilm->target[1]);
	}

	bool showSnapshots();

protected:
	std::shared_ptr<IPlaylist> mPlaylist;
	std::function<bool()> mVideoEnded;

	// Start the video Immediately
	virtual void startVideo() = 0;
	// Stop the video
	virtual void stopVideo() { };

	// Pause/Resume
	virtual void pauseVideo() { stopVideo(); };
	virtual void resumeVideo() { startVideoWithDelay(); };
	virtual bool isPaused() { return false; }

	// Start the video after any configured delay
	void startVideoWithDelay();
	unsigned getStartDelay() const;   // 0 if the power saver shows everything at once

	void	recalcLayout() override;

private:
	// Handle looping the video. Must be called periodically
	virtual void handleLooping();
	
	// Handle any delay to the start of playing the video clip. Must be called periodically
	void handleStartDelay();

	// Manage the playing state of the component
	void manageState();

protected:
	unsigned						mVideoWidth;
	unsigned						mVideoHeight;
	EsFilmOptions* mFilm;   // in Rust, as long as this is there
	std::string						mStaticImagePath;
	ImageComponent					mStaticImage;
	bool							mPlayAudio;

	std::string						mVideoPath;
	std::string						mPlayingVideoPath;

	std::string						mThemedPath;

	bool							mScreensaverActive;
	bool mScreensaverMode;
	bool							mIsTopWindow;
	bool							mEnabled;

	Configuration					mConfig;
};

#endif // ES_CORE_COMPONENTS_VIDEO_COMPONENT_H
