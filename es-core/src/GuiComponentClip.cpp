#include "GuiComponent.h"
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

void GuiComponent::setClipRect(const Vector4f& vec)
{
	mClipRect = vec;
}

void GuiComponent::beginCustomClipRect()
{
	if (!es_components_custom_clip_active(&mClipRect.x(), GuiComponent::isLaunchTransitionRunning))
		return;
	/*
	if (mScale != 1.0)
	{
	    mTransform = Transform4x4f::Identity();
	    mTransform.translate(mPosition);

	    if (!mScreenOffset.empty())
	        mTransform.translate(Vector3f(mScreenOffset, 0.0f));

	    if (mScale != 1.0)
	    {
	        float xOff = mSize.x() * mScaleOrigin.x();
	        float yOff = mSize.y() * mScaleOrigin.y();

	        if (mScaleOrigin != Vector2f::Zero())
	            mTransform.translate(Vector3f(xOff, yOff, 0.0f));

	        mTransform.scale(mScale);

	        if (mScaleOrigin != Vector2f::Zero())
	            mTransform.translate(Vector3f(-xOff, -yOff, 0.0f));
	    }

	    mTransform.translate(Vector3f(mOrigin.x() * mSize.x() * -1, mOrigin.y() * mSize.y() * -1, 0.0f));
	}*/

	Renderer::pushClipRect(mClipRect.x(), mClipRect.y(), mClipRect.z(), mClipRect.w());
}

void GuiComponent::endCustomClipRect()
{
	if (es_components_custom_clip_active(&mClipRect.x(), GuiComponent::isLaunchTransitionRunning))
		Renderer::popClipRect();
}
