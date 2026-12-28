// The size of an ImageComponent: what was asked, and what Rust finds for its texture.
//
// Callers should set the target size through setResize, setMaxSize or setMinSize, before or after the picture is
// loaded.
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "resources/TextureResource.h"

Vector2i ImageComponent::getTextureSize() const
{
	const auto texture = getTexture();
	return texture != nullptr ? texture->getSize() : Vector2i::Zero();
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
	if (!hasImage())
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
	if (es_picture_resize(state()))
		onSizeChanged();
}

void ImageComponent::updateVertices()
{
	if (!es_picture_update_corners(state()))
		return;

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
