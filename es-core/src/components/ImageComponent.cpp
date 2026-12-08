#include "components/ImageComponent.h"

#include "resources/TextureResource.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

ImageComponent::ImageComponent(Window* window, bool forceLoad, bool dynamic)
    : GuiComponent(window),
      mTargetSize(0, 0), mFlipX(false), mFlipY(false), mTargetIsMax(false), mTargetIsMin(false), mColorShift(0xFFFFFFFF),
      mColorShiftEnd(0xFFFFFFFF), mColorGradientHorizontal(true), mFadeOpacity(0), mFading(false),
      mForceLoad(forceLoad), mDynamic(dynamic), mRotateByTargetSize(false), mTopLeftCrop(0.0f, 0.0f), mBottomRightCrop(1.0f, 1.0f),
      mReflection(0.0f, 0.0f), mSharedTexture(true), mCustomShaderEnabled(true)
{
	mTextureLoaded = false;
	mLoadingTextureLoaded = false;
	mSaturation = 1.0f;
	mScaleOrigin = Vector2f::Zero();
	mCheckClipping = true;

	mLinear = false;
	mHorizontalAlignment = ALIGN_CENTER;
	mVerticalAlignment = ALIGN_CENTER;
	mReflectOnBorders = false;
	mAllowFading = true;
	mRoundCorners = 0.0f;

	mPlaylistTimer = 0;
	updateColors();
}

ImageComponent::~ImageComponent()
{
	if (mTexture != nullptr)
		mTexture->setRequired(false);
}

void ImageComponent::setDefaultImage(const std::string& path)
{
	mDefaultPath = path;
}

void ImageComponent::setRotateByTargetSize(bool rotate)
{
	if (mRotateByTargetSize == rotate)
		return;

	mRotateByTargetSize = rotate;
	onRotationChanged();
}

void ImageComponent::cropLeft(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mTopLeftCrop.x() = percent;
}

void ImageComponent::cropTop(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mTopLeftCrop.y() = percent;
}

void ImageComponent::cropRight(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mBottomRightCrop.x() = 1.0f - percent;
}

void ImageComponent::cropBot(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mBottomRightCrop.y() = 1.0f - percent;
}

void ImageComponent::crop(float left, float top, float right, float bot)
{
	cropLeft(left);
	cropTop(top);
	cropRight(right);
	cropBot(bot);
}

void ImageComponent::uncrop()
{
	crop(0, 0, 0, 0);
}

void ImageComponent::setFlipX(bool flip)
{
	if (mFlipX == flip)
		return;

	mFlipX = flip;
	updateVertices();
}

void ImageComponent::setFlipY(bool flip)
{
	if (mFlipY == flip)
		return;

	mFlipY = flip;
	updateVertices();
}

void ImageComponent::setColorShift(unsigned int color)
{
	if (mColorShift == color && mColorShiftEnd == color)
		return;

	mColorShift = color;
	mColorShiftEnd = color;
	updateColors();
}

void ImageComponent::setColorShiftEnd(unsigned int color)
{
	if (mColorShiftEnd == color)
		return;

	mColorShiftEnd = color;
	updateColors();
}

void ImageComponent::setColorGradientHorizontal(bool horizontal)
{
	if (mColorGradientHorizontal == horizontal)
		return;

	mColorGradientHorizontal = horizontal;
	updateColors();
}

void ImageComponent::onOpacityChanged()
{
	updateColors();
}

void ImageComponent::onPaddingChanged()
{
	GuiComponent::onPaddingChanged();
	resize();
	updateVertices();
}

std::vector<HelpPrompt> ImageComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> ret;
	ret.push_back(HelpPrompt(BUTTON_OK, _("SELECT")));
	return ret;
}

void ImageComponent::setRoundCorners(float value)
{
	if (mRoundCorners == value)
		return;

	mRoundCorners = value;
	updateRoundCorners();
}

void ImageComponent::setCustomShader(const Renderer::ShaderInfo& customShader)
{
	Renderer::ShaderInfo sav = mCustomShader;
	mCustomShader = customShader;

	// Restore property values that were set by evaluator
	if (sav.path == customShader.path)
	{
		for (const auto& param : customShader.parameters)
		{
			if (param.second.empty())
			{
				auto it = sav.parameters.find(param.first);
				if (it != sav.parameters.cend() && !it->second.empty())
				{
					mCustomShader.parameters[it->first] = it->second;
				}
			}
		}
	}

	updateRoundCorners();
}

void ImageComponent::setSaturation(float saturation)
{
	mSaturation = saturation;
}
