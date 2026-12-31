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
#include "es_rust_storyboards.h"

bool GuiComponent::isLaunchTransitionRunning = false;

GuiComponent::GuiComponent(Window* window)
    : mWindow(window), mExtraType(ExtraType::BUILTIN), mMousePressed(false)
{
}

GuiComponent::~GuiComponent()
{
	mWindow->removeGui(this);

	cancelAllAnimations();

	mStoryPlayer.reset();

	if (getParent())
		getParent()->removeChild(this);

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
	for (auto child : mChildren)
		TRYCATCH("GuiComponent::input", if (child->input(config, input)) return true)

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

	if (mStoryPlayer)
		es_story_player_update(mStoryPlayer.get(), deltaTime);
}

void GuiComponent::updateChildren(int deltaTime)
{
	if (mChildZIndexDirty)
	{
		mChildZIndexDirty = false;
		sortChildren();
	}

	for (auto child : mChildren)
		TRYCATCH("GuiComponent::updateChildren", child->update(deltaTime))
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

	const EsComponentClip clip = es_components_clip_action(mClipChildren, &mClipRect.x(), GuiComponent::isLaunchTransitionRunning);
	if (clip == ES_COMPONENT_CLIP_CHILDREN)
		Renderer::pushClipRect(rect);
	else if (clip == ES_COMPONENT_CLIP_RECT)
		Renderer::pushClipRect(mClipRect.x(), mClipRect.y(), mClipRect.z(), mClipRect.w());

	renderChildren(trans);

	if (clip == ES_COMPONENT_CLIP_CHILDREN || clip == ES_COMPONENT_CLIP_RECT)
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
	for (auto child : mChildren)
		child->textInput(text);
}

void GuiComponent::onShow()
{
	mShowing = true;

	startStoryPlayer();

	for (auto child : mChildren)
		child->onShow();
}

void GuiComponent::onHide()
{
	mShowing = false;

	pauseStoryboard();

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
	return cmp != nullptr && es_component_has_child(mState.get(), cmp->mState.get());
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
	es_component_room(mState.get(), &size.x(), &inside.x());
	return inside;
}

bool GuiComponent::getLayout(Vector2f& position, Vector2f& size) const
{
	if (mExtraType != ExtraType::EXTRACHILDREN || !getParent())
		return false;

	const Vector4f parent = getParent()->getClientRect();
	Vector4f place;
	es_component_place_in(mState.get(), &parent.x(), &place.x());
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
