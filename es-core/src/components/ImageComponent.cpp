#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "es_rust_core_grid_image.h"
#include "resources/TextureResource.h"
#include "LocaleES.h"
#include "utils/RustText.h"

ImageComponent::ImageComponent(Window* window, bool forceLoad, bool dynamic)
    : RustThemeComponent(window),
      mPicture(es_picture_init(state(), forceLoad)),
      mDynamic(dynamic), mRotateByTargetSize(false), mSharedTexture(true), mLinear(false), mPlaylistTimer(0)
{
	mScaleOrigin = Vector2f::Zero();
}

ImageComponent::~ImageComponent() = default;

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

void ImageComponent::setFlipX(bool flip)
{
	if (mPicture->flipsX == flip)
		return;

	mPicture->flipsX = flip;
	updateVertices();
}

void ImageComponent::setFlipY(bool flip)
{
	if (mPicture->flipsY == flip)
		return;

	mPicture->flipsY = flip;
	updateVertices();
}

void ImageComponent::setColorShift(unsigned int color)
{
	mPicture->color = color;
	setColorShiftEnd(color);
}

void ImageComponent::setColorShiftEnd(unsigned int color)
{
	mPicture->colorEnd = color;
	updateColors();
}

void ImageComponent::setColorGradientHorizontal(bool horizontal)
{
	mPicture->isColorHorizontal = horizontal;
	updateColors();
}

void ImageComponent::updateColors()
{
	es_picture_update_colors(state());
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
	return { HelpPrompt(BUTTON_OK, _("SELECT")) };
}

void ImageComponent::setAllowFading(bool fade)
{
	mPicture->fades = fade;
}

void ImageComponent::setMirroring(Vector2f mirror)
{
	mPicture->reflection[0] = mirror.x();
	mPicture->reflection[1] = mirror.y();
}

void ImageComponent::setHorizontalAlignment(Alignment align)
{
	mPicture->horizontal = align == ALIGN_LEFT ? -1 : (align == ALIGN_RIGHT ? 1 : 0);
}

void ImageComponent::setVerticalAlignment(Alignment align)
{
	mPicture->vertical = align == ALIGN_TOP ? -1 : (align == ALIGN_BOTTOM ? 1 : 0);
}

float ImageComponent::getRoundCorners()
{
	return mPicture->roundCorners;
}

void ImageComponent::setRoundCorners(float value)
{
	if (mPicture->roundCorners == value)
		return;

	mPicture->roundCorners = value;
	updateRoundCorners();
}

void ImageComponent::setSaturation(float saturation)
{
	mPicture->saturation = saturation;
}

void ImageComponent::setAlwaysDrawn()
{
	mPicture->isAlwaysDrawn = true;
}

void ImageComponent::setCustomShader(const Renderer::ShaderInfo& customShader)
{
	const Renderer::ShaderInfo previous = mCustomShader;
	mCustomShader = customShader;

	// Restore property values that were set by evaluator
	if (previous.path == customShader.path)
	{
		for (auto& [name, value] : mCustomShader.parameters)
		{
			const auto it = previous.parameters.find(name);
			const bool hasPrevious = it != previous.parameters.cend();
			const EsText previousValue = hasPrevious ? Utils::RustText::view(it->second) : Utils::RustText::view("");
			std::string merged;
			if (es_core_shader_merge_parameter(Utils::RustText::view(previous.path), Utils::RustText::view(mCustomShader.path), Utils::RustText::view(value), hasPrevious,
			        previousValue, &merged, Utils::RustText::append))
				value = merged;
		}
	}

	updateRoundCorners();
}
