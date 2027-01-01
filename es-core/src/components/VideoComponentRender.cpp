#include "components/VideoComponent.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "Paths.h"
#include <SDL3/SDL_timer.h>
#include "LocaleES.h"
#include "es_rust_core_grid_image.h"

// Draws the current video frame or its snapshot. The video texture is clipped
// to the component's rounded corner when requested, and the snapshot is used
// until the first frame is available or when the video backend cannot render.
void VideoComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();
	/*
	    if (!Renderer::isVisibleOnScreen(trans.translation().x(), trans.translation().y(), mSize.x(), mSize.y()))
	        return;
	        */

	beginCustomClipRect();

	GuiComponent::renderChildren(trans);
	VideoComponent::renderSnapshot(parentTrans);

	endCustomClipRect();

	Renderer::setMatrix(trans);

	if (Settings::DebugImage())
	{
		const Vector2f target = getTargetSize();
		Vector2f targetSizePos = (target - mSize) * mOrigin * -1;
		Renderer::drawRect(targetSizePos.x(), targetSizePos.y(), target.x(), target.y(), 0xFF000033);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0x00000033);
	}

	// Handle the case where the video is delayed
	if (!GuiComponent::isLaunchTransitionRunning)
		handleStartDelay();

	// Handle looping of the video
	handleLooping();
}

void VideoComponent::renderSnapshot(const Transform4x4f& parentTrans)
{
	// This is the case where the video is not currently being displayed. Work out
	// if we need to display a static image
	if (es_video_snapshot_visible(mConfig.showSnapshotNoVideo, mVideoPath.empty(), mFilm->playback.isDelayed, mFilm->playback.fade, mConfig.showSnapshotDelay))
	{
		const float t = es_video_snapshot_opacity(mFilm->playback.fade, getOpacity(), hasStoryBoard());
		if (!es_core_video_snapshot_draws(t))
			return;

		if (!mStaticImage.isStoryBoardRunning("snapshot"))
		{
			const EsVideoSnapshotPaint paint = es_core_video_snapshot_paint(t, getOpacity(), currentStoryBoardHasProperty("scale"), getScale(),
			    mFilm->playback.isPlaying, mConfig.scaleSnapshot);
			mStaticImage.setOpacity(paint.opacity);
			if (paint.updatesScale)
				mStaticImage.setScale(paint.scale);
		}

		mStaticImage.render(parentTrans);
	}
}
