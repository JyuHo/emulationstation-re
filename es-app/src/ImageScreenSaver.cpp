// Image screensaver: one image stretched or fitted to the viewport, clipped to it, with the base
// labels drawn on top. The placement and the stretch follow the settings in
// rust/es-utils/src/screensaver/view.rs.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "ScreenSaverHost.h"
#include "components/ImageComponent.h"
#include "es_rust_screensaver.h"
#include "renderers/Renderer.h"

ImageScreenSaver::ImageScreenSaver(Window* window)
    : GameScreenSaverBase(window)
{
	mImage = nullptr;
}

ImageScreenSaver::~ImageScreenSaver()
{
	if (mImage != nullptr)
		delete mImage;
}

void ImageScreenSaver::setImage(const std::string path)   // NOLINT(performance-unnecessary-value-param)
{
	if (mImage == nullptr)
	{
		mImage = new ImageComponent(mWindow, true);
		mImage->setOrigin(0.5f, 0.5f);

		EsSaverMediaPlan plan = {};
		es_game_saver_image_set(mState, screenSaverHost(), &plan);
		mImage->setPosition(plan.x, plan.y);

		if (plan.stretch)
			mImage->setMinSize(plan.width, plan.height);
		else
			mImage->setMaxSize(plan.width, plan.height);
	}

	mImage->setImage(path);
}

bool ImageScreenSaver::hasImage()
{
	return mImage != nullptr && mImage->hasImage();
}

void ImageScreenSaver::render(const Transform4x4f& transform)
{
	if (mImage)
	{
		mImage->setOpacity(es_game_saver_opacity(mState));

		Renderer::pushClipRect(Vector2i(mViewport.x, mViewport.y), Vector2i(mViewport.w, mViewport.h));
		mImage->render(transform);
		Renderer::popClipRect();
	}

	GameScreenSaverBase::render(transform);
}
