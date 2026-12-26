// The size of an ImageComponent: what was asked, and what Rust finds for its texture.
//
// Callers should set the target size through setResize, setMaxSize or setMinSize, before or after the picture is
// loaded.
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "math/Misc.h"
#include "resources/TextureResource.h"

Vector2i ImageComponent::getTextureSize() const
{
	return mTexture ? mTexture->getSize() : Vector2i::Zero();
}

Vector2f ImageComponent::getTargetSize() const
{
	return Vector2f(mPicture->target[0], mPicture->target[1]);
}

void ImageComponent::setTarget(float width, float height)
{
	mPicture->target[0] = width;
	mPicture->target[1] = height;
}

void ImageComponent::setTargetIsMax()
{
	mPicture->isMax = true;
}

bool ImageComponent::getTargetIsMax()
{
	return mPicture->isMax;
}

Vector2f ImageComponent::getSize() const
{
	Vector2f size;
	es_picture_shown_size(state(), &size.x());
	return size;
}

void ImageComponent::setSize(float w, float h)
{
	if (!mTexture)
	{
		GuiComponent::setSize(w, h);
		return;
	}

	const auto clientSize = getClientRect();

	setTarget(w, h);
	mSize = getTargetSize();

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
	resizeTo(width, height, false, false);
}

void ImageComponent::setMaxSize(float width, float height)
{
	resizeTo(width, height, true, false);
}

void ImageComponent::setMinSize(float width, float height)
{
	resizeTo(width, height, false, true);
}

void ImageComponent::resizeTo(float width, float height, bool isMax, bool isMin)
{
	const Vector2f target(width, height);
	if (mSize.x() != 0 && mSize.y() != 0 && mPicture->isMax == isMax && mPicture->isMin == isMin && getTargetSize() == target)
		return;

	setTarget(width, height);
	mSize = target;
	mPicture->isMax = isMax;
	mPicture->isMin = isMin;
	resize();
}

void ImageComponent::resize()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())
		return;

	const Vector2f textureSize = mTexture->getPhysicalSize();
	if (textureSize == Vector2f::Zero())
		return;

	const float size[2] = { textureSize.x(), textureSize.y() };
	es_picture_resize(state(), size, mTexture->isTiled());
	mTexture->rasterizeAt(Math::rasterSize(mSize.x()), Math::rasterSize(mSize.y()));
	onSizeChanged();
}

void ImageComponent::updateVertices()
{
	const Vector2i pixels = getTextureSize();
	if (pixels == Vector2i::Zero())
		return;

	const float size[2] = { static_cast<float>(pixels.x()), static_cast<float>(pixels.y()) };
	es_picture_update_corners(state(), size, mTexture->isTiled(), mTexture->isScalable());
	updateColors();
	updateRoundCorners();
}

Vector2f ImageComponent::getRotationSize() const
{
	return mRotateByTargetSize ? getTargetSize() : mSize;
}

void ImageComponent::recalcLayout()
{
	Vector2f newPos;
	Vector2f newSize;
	if (!getLayout(newPos, newSize))
		return;

	if (mPosition.v2() != newPos)
		setPosition(newPos.x(), newPos.y());

	if (mSize == newSize)
		return;

	if (mPicture->isMax)
		setMaxSize(newSize);
	else if (mPicture->isMin)
		setMinSize(newSize);
	else
		setResize(newSize);
}

const MaxSizeInfo ImageComponent::getMaxSizeInfo()
{
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	EsPictureLimit limit = {};
	if (!es_picture_loaded_size(state(), screen, &limit))
		return MaxSizeInfo::Empty;

	return MaxSizeInfo(Vector2f(limit.width, limit.height), limit.covers);
}
