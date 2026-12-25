#include "GuiComponent.h"
#include "es_rust.h"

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

bool GuiComponent::isLaunchTransitionRunning = false;

GuiComponent::GuiComponent(Window* window)
    : mWindow(window), mParent(nullptr), mPosition(Vector3f::Zero()), mOrigin(Vector2f::Zero()),
      mRotationOrigin(0.5, 0.5), mSize(Vector2f::Zero()), mScaleOrigin(0.5f, 0.5f), mScreenOffset(0.0f), mSourceBounds(Vector4f::Zero()),
      mShowing(false), mVisible(true), mTransformDirty(true), mChildZIndexDirty(false), mIsMouseOver(false), mClipChildren(false),
      mOpacity(255), mPadding(Vector4f(0, 0, 0, 0)), mExtraType(ExtraType::BUILTIN), mMousePressed(false), mAmbientOpacity(255), mTransform(Transform4x4f::Identity()), mStoryboardAnimator(nullptr)
{
	mClipRect = Vector4f();
}

GuiComponent::~GuiComponent()
{
	mWindow->removeGui(this);

	cancelAllAnimations();

	if (mStoryboardAnimator != nullptr)
	{
		delete mStoryboardAnimator;
		mStoryboardAnimator = nullptr;
	}

	if (mParent)
		mParent->removeChild(this);

	for (int i = (int)getChildCount() - 1; i >= 0; i--)
	{
		auto child = getChild(i);

		if (child->mExtraType == ExtraType::EXTRACHILDREN)
			delete child;
		else
			child->setParent(NULL);
	}
}

// Core lifecycle and rendering.
//
// input() dispatches to children first, then to the component itself, so
// overlays can consume events before the view underneath. update() advances
// animations and children, while render() applies the transform and clips the
// component before drawing its own content and then its children. Visibility,
// show/hide and screen-saver hooks are kept here because they control that
// same lifecycle. Geometry and mouse handling live in the companion files.
// Keeping the dispatch order in one place also makes the overrides below
// predictable: subclasses only need to call the base implementation when the
// default child-first behavior is still wanted.
bool GuiComponent::input(InputConfig* config, Input input)
{
	for (auto it = mChildren.cbegin(), next_it = it; it != mChildren.cend(); it = next_it)
	{
		++next_it;
		TRYCATCH("GuiComponent::input", if ((*it)->input(config, input)) return true)
	}

	return false;
}

void GuiComponent::updateSelf(int deltaTime)
{
	if (mAnimationMap.size())
	{
		for (auto it = mAnimationMap.cbegin(), next_it = it; it != mAnimationMap.cend(); it = next_it)
		{
			++next_it;
			advanceAnimation(it->first, deltaTime);
		}
	}

	if (mStoryboardAnimator != nullptr)
		mStoryboardAnimator->update(deltaTime);
}

void GuiComponent::updateChildren(int deltaTime)
{
	if (mChildZIndexDirty)
	{
		mChildZIndexDirty = false;
		sortChildren();
	}

	for (auto it = mChildren.cbegin(), next_it = it; it != mChildren.cend(); it = next_it)
	{
		++next_it;
		TRYCATCH("GuiComponent::updateChildren", (*it)->update(deltaTime))
	}
}

void GuiComponent::update(int deltaTime)
{
	updateSelf(deltaTime);
	updateChildren(deltaTime);
}

void GuiComponent::render(const Transform4x4f& parentTrans)
{
	if (mChildren.empty() || !mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);

	// Don't use soft clip if rotation applied : let renderer do the work
	if (mRotation == 0 && trans.r0().y() == 0 && !Renderer::isVisibleOnScreen(rect))
		return;

	if (mClipChildren)
		Renderer::pushClipRect(rect);
	else if (!mClipRect.empty() && !GuiComponent::isLaunchTransitionRunning)
		Renderer::pushClipRect(mClipRect.x(), mClipRect.y(), mClipRect.z(), mClipRect.w());

	renderChildren(trans);

	if (mClipChildren)
		Renderer::popClipRect();
	else if (!mClipRect.empty() && !GuiComponent::isLaunchTransitionRunning)
		Renderer::popClipRect();
}

void GuiComponent::renderChildren(const Transform4x4f& transform) const
{
	for (auto child : mChildren)
		if (child->mVisible)
			TRYCATCH("GuiComponent::renderChildren", child->render(transform));
}

void GuiComponent::setValue(const std::string& /*value*/)
{
}

std::string GuiComponent::getValue() const
{
	return "";
}

void GuiComponent::textInput(const char* text)
{
	for (auto iter = mChildren.cbegin(); iter != mChildren.cend(); iter++)
		(*iter)->textInput(text);
}

bool GuiComponent::storyBoardExists(const std::string& name, const std::string& propertyName)
{
	if (mStoryBoards.size() > 0)
	{
		auto it = mStoryBoards.find(name);
		if (it == mStoryBoards.cend())
			return false;

		if (propertyName.empty())
			return true;

		for (auto animation : it->second->animations)
			if (animation->propertyName == propertyName)
				return true;
	}

	return false;
}

bool GuiComponent::selectStoryboard(const std::string& name)
{
	if (mStoryboardAnimator != nullptr && mStoryboardAnimator->getName() == name)
		return true;

	auto sb = mStoryBoards.find(name);
	if (sb != mStoryBoards.cend())
	{
		if (mStoryboardAnimator != nullptr)
		{
			mStoryboardAnimator->reset();
			delete mStoryboardAnimator;
			mStoryboardAnimator = nullptr;
		}

		mStoryboardAnimator = new StoryboardAnimator(this, sb->second);
		return true;
	}

	return false;
}

bool GuiComponent::applyStoryboard(const ThemeData::ThemeElement* elem, const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	if (mStoryboardAnimator != nullptr)
	{
		mStoryboardAnimator->reset();
		delete mStoryboardAnimator;
		mStoryboardAnimator = nullptr;
	}

	mStoryBoards = elem->mStoryBoards;
	return selectStoryboard(name);
}

void GuiComponent::stopStoryboard()
{
	if (mStoryboardAnimator)
		mStoryboardAnimator->stop();
}

void GuiComponent::startStoryboard()
{
	if (mStoryboardAnimator)
		mStoryboardAnimator->reset();
}

void GuiComponent::onShow()
{
	mShowing = true;

	if (mStoryboardAnimator != nullptr)
		mStoryboardAnimator->reset();

	for (auto child : mChildren)
		child->onShow();
}

void GuiComponent::onHide()
{
	mShowing = false;

	if (mStoryboardAnimator != nullptr)
		mStoryboardAnimator->pause();

	for (auto child : mChildren)
		child->onHide();
}

void GuiComponent::onScreenSaverActivate()
{
	for (auto child : mChildren)
		child->onScreenSaverActivate();
}

void GuiComponent::onScreenSaverDeactivate()
{
	for (auto child : mChildren)
		child->onScreenSaverDeactivate();
}

void GuiComponent::topWindow(bool isTop)
{
	for (auto child : mChildren)
		child->topWindow(isTop);
}

bool GuiComponent::isChild(GuiComponent* cmp)
{
	for (auto i = mChildren.cbegin(); i != mChildren.cend(); i++)
		if (*i == cmp)
			return true;

	return false;
}

void GuiComponent::onPositionChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onOriginChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onRotationOriginChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onRotationChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onScaleChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onScaleOriginChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onScreenOffsetChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onSizeChanged()
{
	mTransformDirty = true;
}

void GuiComponent::onPaddingChanged()
{
	mTransformDirty = true;
}

Vector4f GuiComponent::getClientRect() const
{
	const Vector2f size = getSize();
	Vector4f inside;
	es_component_inside(&size.x(), &mPadding.x(), &inside.x());
	return inside;
}

bool GuiComponent::getLayout(Vector2f& position, Vector2f& size) const
{
	if (mExtraType != ExtraType::EXTRACHILDREN || !getParent())
		return false;

	const Vector4f parent = getParent()->getClientRect();
	Vector4f place;
	es_component_in_parent(&mSourceBounds.x(), &parent.x(), &place.x());
	position = place.xy();
	size = place.zw();
	return true;
}

void GuiComponent::recalcChildrenLayout()
{
	for (auto child : mChildren)
		child->recalcLayout();
}

void GuiComponent::recalcLayout()
{
	Vector2f newPos;
	Vector2f newSize;
	if (!getLayout(newPos, newSize))
		return;

	if (mPosition.v2() != newPos)
		setPosition(newPos.x(), newPos.y());

	if (mSize != newSize)
		setSize(newSize.x(), newSize.y());
}
