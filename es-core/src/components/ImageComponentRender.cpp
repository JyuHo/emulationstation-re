// What Rust cannot do yet to draw an ImageComponent: the textures, and the calls to the renderer.
#include "components/ImageComponent.h"

#include "components/RustCanvas.h"
#include "components/RustPicture.h"
#include "es_rust_picture.h"
#include "resources/TextureResource.h"
#include "Settings.h"

#include <algorithm>

void ImageComponent::updateRoundCorners()
{
	es_picture_update_cut(state(), mPicture->roundCorners > 0 && Renderer::shaderSupportsCornerSize(mCustomShader.path));
}

// A blank texture is there until the one of the picture is loaded
bool ImageComponent::bindTexture()
{
	return mTexture != nullptr && mTexture->bind();
}

void ImageComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	watchTextureLoading();   // Required when hosted in a grid/list

	if (!mTextureLoaded && mTexture && !mTexture->isLoaded())
	{
		mTexture->bind();
		return;
	}
	mPicture->hasTexture = mTexture != nullptr;

	EsWidgetCanvas canvas = rustCanvas(this);
	canvas.picture = [](void* component, const EsWidgetVertex* vertices, const EsPictureLook* look)
	{
		auto* image = static_cast<ImageComponent*>(static_cast<RustComponent*>(component));
		drawRustPicture(vertices, *look, image->mCustomShader);
	};
	canvas.outline = [](void* component, const float* transform, const float* area, bool isTarget)
	{ static_cast<ImageComponent*>(static_cast<RustComponent*>(component))->drawOutline(transform, area, isTarget); };
	canvas.clip = [](void* component, bool isOn)
	{
		auto* image = static_cast<ImageComponent*>(static_cast<RustComponent*>(component));
		isOn ? image->beginCustomClipRect() : image->endCustomClipRect();
	};

	getTransform();   // up to date: it can turn around its target
	Transform4x4f parent = parentTrans;
	Transform4x4f place;
	if (!es_widget_render(state(), &parent.r0().x(), &canvas, &place.r0().x()))
		return;

	renderChildren(place);
	es_widget_render_over(state(), &place.r0().x(), &canvas);
}

// To find the mistakes of a theme
void ImageComponent::drawOutline(const float* transform, const float* area, bool isTarget)
{
	const bool isPointed = Settings::DebugMouse() && mIsMouseOver;
	if (!Settings::DebugImage() && (isTarget || !isPointed))
		return;

	Transform4x4f place;
	std::copy_n(transform, 16, &place.r0().x());
	Renderer::setMatrix(place);
	const unsigned int color = isTarget || isPointed ? 0xFF000033 : 0x00000033;
	Renderer::drawRect(area[0], area[1], area[2], area[3], color, color);
}
