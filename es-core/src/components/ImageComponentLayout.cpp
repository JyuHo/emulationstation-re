#include "resources/TextureResource.h"
#include "es_rust.h"

// Image geometry for ImageComponent.
//
// Target size, padding, cropping and flip flags are combined here
// before the textured quad is sent to the renderer. Keeping the math
// in one place avoids duplicating aspect-ratio rules in callers.
//
// resize() updates the concrete size, updateVertices() rebuilds the
// quad and recalcLayout() forwards size changes to children.
//
// Callers should set the target size through setResize/setMaxSize or

#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

Vector2i ImageComponent::getTextureSize() const
{
	if (mTexture /* && mTexture->isLoaded()*/)
		return mTexture->getSize();

	return Vector2i::Zero();
}

Vector2f ImageComponent::getSize() const
{
	const EsImage image = getImage();
	Vector2f size;
	es_image_shown_size(&image, &size.x());
	return size;
}

void ImageComponent::setSize(float w, float h)
{
	if (!mTexture)
	{
		GuiComponent::setSize(w, h);
		return;
	}

	auto clientSize = getClientRect();

	mTargetSize = Vector2f(w, h);
	mSize = mTargetSize;

	resize();
	onSizeChanged();

	if (mChildren.size() && clientSize != getClientRect())
		recalcChildrenLayout();
}

void ImageComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	updateVertices();
	recalcChildrenLayout();
}

void ImageComponent::setResize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && !mTargetIsMax && !mTargetIsMin && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = false;
	mTargetIsMin = false;
	resize();
}

void ImageComponent::setMaxSize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && mTargetIsMax && !mTargetIsMin && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = true;
	mTargetIsMin = false;
	resize();
}

void ImageComponent::setMinSize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && mTargetIsMin && !mTargetIsMax && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = false;
	mTargetIsMin = true;
	resize();
}

Vector2f ImageComponent::getRotationSize() const
{
	return mRotateByTargetSize ? mTargetSize : mSize;
}

void ImageComponent::recalcLayout()
{
	Vector2f newPos;
	Vector2f newSize;
	if (!getLayout(newPos, newSize))
		return;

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

const MaxSizeInfo ImageComponent::getMaxSizeInfo()
{
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	const EsImage image = getImage();
	EsPictureLimit limit = {};
	if (!es_image_loaded_size(&image, screen, &limit))
		return MaxSizeInfo::Empty;

	return MaxSizeInfo(Vector2f(limit.width, limit.height), limit.covers);
}
