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

// Theme property access.
//
// getProperty() reports the geometry and style values that themes can bind,
// taking the parent client rectangle into account so positions and sizes are
// expressed in the same space as the theme. setProperty() applies the inverse
// mapping and marks the transform dirty when a geometry value changes.
ThemeData::ThemeElement::Property GuiComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	if (getParent() != nullptr && getParent()->isKindOf<ScrollableContainer>())
	{
		if (name == "pos" || name == "x" || name == "y" || name == "size" || name == "w" || name == "h" || name == "offset" || name == "offsetX" || name == "offsetY")
			return getParent()->getProperty(name);
	}

	Vector2f screenScale = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector4f clientRectangle = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());
	// Vector2f offset = Vector2f(clientRectangle.x(), clientRectangle.y());

	if (name == "pos")
		return Vector2f(mPosition.x() - clientRectangle.x(), mPosition.y() - clientRectangle.y()) / scale;

	if (name == "x")
		return (mPosition.x() - clientRectangle.x()) / scale.x();

	if (name == "y")
		return (mPosition.y() - clientRectangle.y()) / scale.y();

	if (name == "size")
		return mSize / scale;

	if (name == "w")
		return mSize.x() / scale.x();

	if (name == "h")
		return mSize.y() / scale.y();

	if (name == "origin")
		return getOrigin();

	if (name == "rotation")
		return getRotationDegrees();

	if (name == "rotationOrigin")
		return getRotationOrigin();

	if (name == "opacity")
		return mOpacity / 255.0f;

	if (name == "zIndex")
		return getZIndex();

	if (name == "scale")
		return getScale();

	if (name == "padding")
		return mPadding;

	if (name == "scaleOrigin")
		return getScaleOrigin();

	if (name == "offset")
		return mScreenOffset / screenScale;

	if (name == "offsetX")
		return mScreenOffset.x() / screenScale.x();

	if (name == "offsetY")
		return mScreenOffset.y() / screenScale.y();

	if (name == "clipRect")
		return Vector4f(mClipRect.x() / screenScale.x(), mClipRect.y() / screenScale.y(), mClipRect.z() / screenScale.x(), mClipRect.w() / screenScale.y());

	if (name == "sound")
		return mStoryBoardSound;

	if (name == "visible")
		return mVisible;

	ThemeData::ThemeElement::Property unk;
	unk.type = ThemeData::ThemeElement::Property::Unknown;
	return unk;
}

void GuiComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	Vector2f screenScale = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector4f clientRectangle = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());
	Vector2f offset = Vector2f(clientRectangle.x(), clientRectangle.y());

	if (getParent() != nullptr && getParent()->isKindOf<ScrollableContainer>())
	{
		if (name == "pos" || name == "x" || name == "y" || name == "size" || name == "w" || name == "h" || name == "offset" || name == "offsetX" || name == "offsetY")
		{
			getParent()->setProperty(name, value);
			return;
		}
	}

	switch (value.type)
	{
	case ThemeData::ThemeElement::Property::PropertyType::Pair:

		if (name == "pos")
		{
			mSourceBounds.xy() = value.v;
			setPosition(Vector3f(offset.x() + value.v.x() * scale.x(), offset.y() + value.v.y() * scale.y(), 0));
		}
		else if (name == "size")
		{
			mSourceBounds.zw() = value.v;
			setSize(Vector2f(value.v.x() * scale.x(), value.v.y() * scale.y()));
		}
		else if (name == "origin")
			setOrigin(Vector2f(value.v.x(), value.v.y()));
		else if (name == "rotationOrigin")
			setRotationOrigin(Vector2f(value.v.x(), value.v.y()));
		else if (name == "scaleOrigin")
			setScaleOrigin(Vector2f(value.v.x(), value.v.y()));
		else if (name == "offset")
			setScreenOffset(Vector2f(value.v.x() * screenScale.x(), value.v.y() * screenScale.y()));

		break;

	case ThemeData::ThemeElement::Property::PropertyType::Float:

		if (name == "x")
		{
			mSourceBounds.x() = value.f;
			setPosition(Vector3f(offset.x() + value.f * scale.x(), mPosition.y(), 0));
		}
		else if (name == "y")
		{
			mSourceBounds.y() = value.f;
			setPosition(Vector3f(mPosition.x(), offset.y() + value.f * scale.y(), 0));
		}
		else if (name == "w")
		{
			mSourceBounds.z() = value.f;
			setSize(Vector2f(value.f * scale.x(), mSize.y()));
		}
		else if (name == "h")
		{
			mSourceBounds.w() = value.f;
			setSize(Vector2f(mSize.x(), value.f * scale.y()));
		}
		else if (name == "rotation")
			setRotationDegrees(value.f);
		else if (name == "zIndex")
			setZIndex(value.f);
		else if (name == "opacity")
			setOpacity(value.f * 255.0f);
		else if (name == "scale")
			setScale(value.f);
		else if (name == "offsetX")
			setScreenOffset(Vector2f(value.f * screenScale.x(), mScreenOffset.y()));
		else if (name == "offsetY")
			setScreenOffset(Vector2f(mScreenOffset.x(), value.f * screenScale.y()));

		break;

	case ThemeData::ThemeElement::Property::PropertyType::Rect:
		if (name == "clipRect")
			setClipRect(Vector4f(value.r.x() * screenScale.x(), value.r.y() * screenScale.y(), value.r.z() * screenScale.x(), value.r.w() * screenScale.y()));
		else if (name == "padding")
			setPadding(value.r);

		break;

	case ThemeData::ThemeElement::Property::PropertyType::Bool:
		if (name == "visible")
			setVisible(value.b);

		break;

	case ThemeData::ThemeElement::Property::PropertyType::String:
		if (name == "sound" && mStoryBoardSound != value.s)
		{
			mStoryBoardSound = value.s;

			if (!mStoryBoardSound.empty())
				Sound::get(mStoryBoardSound)->play();
		}

		break;
	default:
		break;
	}

	mTransformDirty = true;
}
