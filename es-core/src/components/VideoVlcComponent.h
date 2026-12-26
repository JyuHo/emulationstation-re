#pragma once
#ifndef ES_CORE_COMPONENTS_VIDEO_VLC_COMPONENT_H
#define ES_CORE_COMPONENTS_VIDEO_VLC_COMPONENT_H

#include <atomic>
#include "VideoComponent.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include <mutex>

struct libvlc_instance_t;
struct libvlc_media_t;
struct libvlc_media_player_t;

struct VideoContext 
{
	VideoContext()
	{
		surfaces[0] = nullptr;
		surfaces[1] = nullptr;
		hasFrame[0] = false;
		hasFrame[1] = false;
		surfaceId = 0;
	}

	~VideoContext()
	{
		if (surfaces[0])
			delete[] surfaces[0];

		if (surfaces[1])
			delete[] surfaces[1];

		surfaces[0] = nullptr;
		surfaces[1] = nullptr;
	}

	int					surfaceId;
	unsigned char*		surfaces[2];	
	std::mutex			mutexes[2];
	bool				hasFrame[2];

	std::atomic<bool> isShown{ false };   // its first picture is there
};


namespace VideoVlcFlags
{
	enum VideoVlcEffect
	{
		NONE,
		BUMP,
		SIZE,
		SLIDERIGHT
	};
}

struct EsImage;

class VideoVlcComponent : public VideoComponent
{
	// Structure that groups together the configuration of the video component
	struct Configuration
	{
		unsigned						startDelay;
		bool							showSnapshotNoVideo;
		bool							showSnapshotDelay;
		std::string						defaultVideoPath;
	};

public:
	static void init();

	VideoVlcComponent(Window* window);
	~VideoVlcComponent() override;

	void render(const Transform4x4f& parentTrans) override;

	// Resize the video to fit this size. If one axis is zero, scale that axis to maintain aspect ratio.
	// If both are non-zero, potentially break the aspect ratio.  If both are zero, no resizing.
	// Can be set before or after a video is loaded.
	// setMaxSize() and setResize() are mutually exclusive.
	void setResize(float width, float height) override;

	// Resize the video to be as large as possible but fit within a box of this size.
	// Can be set before or after a video is loaded.
	// Never breaks the aspect ratio. setMaxSize() and setResize() are mutually exclusive.
	void setMaxSize(float width, float height) override;
	void setMinSize(float width, float height) override;

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;
	void update(int deltaTime) override;	

	void	setColorShift(unsigned int color);

	void onShow() override;

	ThemeData::ThemeElement::Property getProperty(const std::string name) override;
	void setProperty(const std::string name, const ThemeData::ThemeElement::Property& value) override;

	void setEffect(VideoVlcFlags::VideoVlcEffect effect) { mEffect = effect; }

	bool getLinearSmooth() { return mLinearSmooth; }
	void setLinearSmooth(bool value = true) { mLinearSmooth = value; }

	void setSaturation(float saturation);

	void setRoundCorners(float value) override;
	void onSizeChanged() override;
	void onPaddingChanged() override;
	
	Vector2f getSize() const override;

private:
	// Calculates the correct mSize from our resizing information (set by setResize/setMaxSize).
	// Used internally whenever the resizing parameters or texture change.
	void resize();
	EsImage getImage() const;
	// Start the video Immediately
	void startVideo() override;
	// Stop the video
	void stopVideo() override;

	void pauseVideo() override;
	void resumeVideo() override;
	bool isPaused() override;

	// Handle looping the video. Must be called periodically
	void handleLooping() override;

	void onVideoStarted() override;

	VideoContext* createContext();

	void onMediaParsed();
	bool mIsParsing;

  private:
	static libvlc_instance_t*		mVLC;
	libvlc_media_t*					mMedia;
	libvlc_media_player_t*			mMediaPlayer;
	VideoContext*					mContext;
	std::shared_ptr<TextureResource> mTexture;

	std::string					    mSubtitlePath;
	std::string					    mSubtitleTmpFile;
	Renderer::ShaderInfo			mCustomShader;

	VideoVlcFlags::VideoVlcEffect	mEffect;

	unsigned int					mColorShift;
	int								mElapsed;

	int								mCurrentLoop;
	int								mLoops;

	bool							mLinearSmooth;
	float							mSaturation;

	void updateVertices();
	void updateColors();
	void updateRoundCorners();
	
	Renderer::Vertex				mVertices[4];
	std::vector<Renderer::Vertex>	mRoundCornerStencil;

	Vector2f mTopLeftCrop;
	Vector2f mBottomRightCrop;
};

#endif // ES_CORE_COMPONENTS_VIDEO_VLC_COMPONENT_H
