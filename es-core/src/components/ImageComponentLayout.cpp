#include "resources/TextureResource.h"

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
	if (mTargetIsMax && mPadding != Vector4f::Zero())
	{
		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

		if (mSize.x() == targetSize.x())
			return Vector2f(mSize.x() + mPadding.x() + mPadding.z(), mSize.y());
		else if (mSize.y() == targetSize.y())
			return Vector2f(mSize.x(), mSize.y() + mPadding.y() + mPadding.w());
	}

	return GuiComponent::getSize() * (mBottomRightCrop - mTopLeftCrop);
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
	if (mExtraType != ExtraType::EXTRACHILDREN || !getParent())
		return;

	Vector4f clientRectangle = getParent()->getClientRect();
	Vector2f newPos = mSourceBounds.xy() * clientRectangle.zw() + clientRectangle.xy();
	Vector2f newSize = mSourceBounds.zw() * clientRectangle.zw();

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
	if (!mSize.empty())
	{
		float maxScale = 1.0f;

		/*
		float maxScale = Math::max(1.0f, mScale);

		GuiComponent* comp = this;
		while (comp != nullptr)
		{
		    for (auto storyBoard : comp->getStoryBoards())
		    {
		        if (storyBoard.second == nullptr)
		            continue;

		        for (auto anim : storyBoard.second->animations)
		        {
		            if (anim->propertyName != "scale")
		                continue;

		            if (comp == this)
		            {
		                if (anim->from.type == ThemeData::ThemeElement::Property::PropertyType::Float && anim->from.f > maxScale)
		                    maxScale = anim->from.f;

		                if (anim->to.type == ThemeData::ThemeElement::Property::PropertyType::Float && anim->to.f > maxScale)
		                    maxScale = anim->to.f;
		            }
		            else
		            {
		                float localScale = 1.0f;

		                if (anim->from.type == ThemeData::ThemeElement::Property::PropertyType::Float && anim->from.f > localScale)
		                    localScale = anim->from.f;

		                if (anim->to.type == ThemeData::ThemeElement::Property::PropertyType::Float && anim->to.f > localScale)
		                    localScale = anim->to.f;

		                maxScale *= localScale;
		            }
		        }
		    }

		    comp = comp->getParent();
		}
		*/
		if (mTargetSize.empty())
		{
			auto size = mSize - mPadding.xy() - mPadding.zw();
			size *= maxScale;

			// Make sure it's not bigger that screen res
			if (size.x() > Renderer::getScreenWidth() || size.y() > Renderer::getScreenHeight())
				size = ImageIO::adjustPictureSizeF(size, Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight()), mTargetIsMin);

			if (size.x() > 32 && size.y() > 32)
				return MaxSizeInfo(size, mTargetIsMin);

			return MaxSizeInfo::Empty;
		}

		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();
		targetSize *= maxScale;

		// Make sure it's not bigger that screen res
		if (targetSize.x() > Renderer::getScreenWidth() || targetSize.y() > Renderer::getScreenHeight())
			targetSize = ImageIO::adjustPictureSizeF(targetSize, Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight()), mTargetIsMin);

		if (targetSize.x() > 32 && targetSize.y() > 32)
			return MaxSizeInfo(targetSize, mTargetIsMin);
	}

	return MaxSizeInfo::Empty;
}
