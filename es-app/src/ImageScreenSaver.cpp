// Image screensaver: one image stretched or fitted to the viewport, clipped to it, with the base
// labels drawn on top.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "FileData.h"
#include "Log.h"
#include "PowerSaver.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "views/ViewController.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoVlcComponent.h"
#include "math/Vector2i.h"
#include "utils/FileSystemUtil.h"
#include "utils/Randomizer.h"
#include "views/gamelist/IGameListView.h"

#include <algorithm>
#include <string>
#include <unordered_set>
#include <vector>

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
		mImage->setPosition(mViewport.x + mViewport.w / 2.0f, mViewport.y + mViewport.h / 2.0f);

		if (Settings::getInstance()->getBool("SlideshowScreenSaverStretch"))
			mImage->setMinSize((float)mViewport.w, (float)mViewport.h);
		else
			mImage->setMaxSize((float)mViewport.w, (float)mViewport.h);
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
		mImage->setOpacity(mOpacity);

		Renderer::pushClipRect(Vector2i(mViewport.x, mViewport.y), Vector2i(mViewport.w, mViewport.h));
		mImage->render(transform);
		Renderer::popClipRect();
	}

	GameScreenSaverBase::render(transform);
}
