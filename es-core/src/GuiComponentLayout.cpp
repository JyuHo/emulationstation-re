#include "GuiComponent.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "anim/StoryboardAnimator.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

// Geometry and transform properties.
//
// Position, origin, size, rotation, scale and z-index all raise the transform
// dirty flag so getTransform() rebuilds the matrix lazily. The on*Changed()
// callbacks let subclasses react to a property change without duplicating the
// setters, and the layout helpers keep padding and client rect calculations in
// one place.
Vector3f GuiComponent::getPosition() const
{
	return mPosition;
}

void GuiComponent::setPosition(float x, float y, float z)
{
	auto position = Vector3f(x, y, z);
	if (position == mPosition)
		return;

	mPosition = position;
	onPositionChanged();
}

Vector2f GuiComponent::getOrigin() const
{
	return mOrigin;
}

void GuiComponent::setOrigin(float x, float y)
{
	auto origin = Vector2f(x, y);
	if (origin == mOrigin)
		return;

	mOrigin = origin;
	onOriginChanged();
}

Vector2f GuiComponent::getRotationOrigin() const
{
	return mRotationOrigin;
}

void GuiComponent::setRotationOrigin(float x, float y)
{
	auto origin = Vector2f(x, y);
	if (origin == mRotationOrigin)
		return;

	mRotationOrigin = origin;
	onRotationOriginChanged();
}

Vector2f GuiComponent::getSize() const
{
	return mSize;
}

void GuiComponent::setSize(float w, float h)
{
	auto oldClientSize = getClientRect();
	auto size = Vector2f(w, h);
	// if (size == mSize)
	//	return;

	mSize = size;
	onSizeChanged();

	auto clientSize = getClientRect();

	if (mChildren.size() && oldClientSize != clientSize)
		recalcChildrenLayout();
}

void GuiComponent::setPadding(const Vector4f padding)
{
	if (mPadding == padding)
		return;

	auto oldClientSize = getClientRect();

	mPadding = padding;
	onPaddingChanged();

	auto clientSize = getClientRect();

	if (mChildren.size() && oldClientSize != clientSize)
		recalcChildrenLayout();
}

float GuiComponent::getRotation() const
{
	return mRotation;
}

float GuiComponent::getRotationDegrees() const
{
	return ES_RAD_TO_DEG(mRotation);
}

void GuiComponent::setRotation(float rotation)
{
	if (rotation == mRotation)
		return;

	mRotation = rotation;
	onRotationChanged();
}

float GuiComponent::getScale() const
{
	return mScale;
}

void GuiComponent::setScale(float scale)
{
	if (scale == mScale)
		return;

	mScale = scale;
	onScaleChanged();
}

Vector2f GuiComponent::getScaleOrigin() const
{
	return mScaleOrigin;
}

void GuiComponent::setScaleOrigin(const Vector2f& scaleOrigin)
{
	if (scaleOrigin == mScaleOrigin)
		return;

	mScaleOrigin = scaleOrigin;
	onScaleOriginChanged();
}

Vector2f GuiComponent::getScreenOffset() const
{
	return mScreenOffset;
}

void GuiComponent::setScreenOffset(const Vector2f& screenOffset)
{
	if (screenOffset == mScreenOffset)
		return;

	mScreenOffset = screenOffset;
	onScreenOffsetChanged();
}

float GuiComponent::getZIndex() const
{
	return mZIndex;
}

void GuiComponent::setZIndex(float z)
{
	if (mZIndex == z)
		return;

	mZIndex = z;

	if (mParent != nullptr)
		mParent->mChildZIndexDirty = true;
}

float GuiComponent::getDefaultZIndex() const
{
	return mDefaultZIndex;
}

void GuiComponent::setDefaultZIndex(float z)
{
	mDefaultZIndex = z;
}

bool GuiComponent::isVisible() const
{
	return mVisible;
}
void GuiComponent::setVisible(bool visible)
{
	mVisible = visible;
}

Vector2f GuiComponent::getCenter() const
{
	return Vector2f(mPosition.x() - (getSize().x() * mOrigin.x()) + getSize().x() / 2,
	    mPosition.y() - (getSize().y() * mOrigin.y()) + getSize().y() / 2);
}

// Children stuff.
unsigned char GuiComponent::getOpacity() const
{
	if (mAmbientOpacity == 255)
		return mOpacity;

	return (unsigned char)(((int)mOpacity * (int)mAmbientOpacity) / 255);
}

void GuiComponent::setOpacity(unsigned char opacity)
{
	if (mOpacity == opacity)
		return;

	mOpacity = opacity;
	onOpacityChanged();

	auto ambientOpacity = getOpacity();
	for (auto it : mChildren)
		it->setAmbientOpacity(ambientOpacity);
}

void GuiComponent::setAmbientOpacity(unsigned char opacity)
{
	if (mAmbientOpacity == opacity)
		return;

	mAmbientOpacity = opacity;
	onOpacityChanged();

	auto ambientOpacity = getOpacity();
	for (auto it : mChildren)
		it->setAmbientOpacity(ambientOpacity);
}

const Transform4x4f& GuiComponent::getTransform()
{
	if (!mTransformDirty)
		return mTransform;

	mTransformDirty = false;
	mTransform = Transform4x4f::Identity();
	mTransform.translate(mPosition);

	if (!mScreenOffset.empty())
		mTransform.translate(mScreenOffset.x(), mScreenOffset.y());

	if (mScale != 1.0)
	{
		float xOff = mSize.x() * mScaleOrigin.x();
		float yOff = mSize.y() * mScaleOrigin.y();

		if (mScaleOrigin != Vector2f::Zero())
			mTransform.translate(xOff, yOff);

		mTransform.scale(mScale);

		if (mScaleOrigin != Vector2f::Zero())
			mTransform.translate(-xOff, -yOff);
	}

	if (mRotation != 0.0)
	{
		// Calculate offset as difference between origin and rotation origin
		Vector2f rotationSize = getRotationSize();
		float xOff = (mOrigin.x() - mRotationOrigin.x()) * rotationSize.x();
		float yOff = (mOrigin.y() - mRotationOrigin.y()) * rotationSize.y();

		// transform to offset point
		if (xOff != 0.0 || yOff != 0.0)
			mTransform.translate(xOff * -1, yOff * -1);

		// apply rotation transform
		mTransform.rotateZ(mRotation);

		// Tranform back to original point
		if (xOff != 0.0 || yOff != 0.0)
			mTransform.translate(xOff, yOff);
	}

	mTransform.translate(mOrigin.x() * mSize.x() * -1, mOrigin.y() * mSize.y() * -1);
	return mTransform;
}
