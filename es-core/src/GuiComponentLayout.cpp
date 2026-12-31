#include "GuiComponent.h"
#include "es_rust.h"
#include "es_rust_core_components_a.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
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

	if (es_components_relayout_children(!mChildren.empty(), &oldClientSize.x(), &clientSize.x()))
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

	if (es_components_relayout_children(!mChildren.empty(), &oldClientSize.x(), &clientSize.x()))
		recalcChildrenLayout();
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

void GuiComponent::setScaleOrigin(const Vector2f& scaleOrigin)
{
	if (scaleOrigin == mScaleOrigin)
		return;

	mScaleOrigin = scaleOrigin;
	onScaleOriginChanged();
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
	es_component_set_z_index(mState.get(), z);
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
	const Vector2f size = getSize();
	Vector2f center;
	es_components_center(&mPosition.x(), &size.x(), &mOrigin.x(), &center.x());
	return center;
}

// Children stuff.
unsigned char GuiComponent::getOpacity() const
{
	return es_component_seen_opacity(mState.get());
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

	const Vector2f turned = getRotationSize();
	es_component_update_transform(mState.get(), &turned.x());
	return mTransform;
}
