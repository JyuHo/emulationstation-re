// What Rust cannot do yet to draw an ImageComponent: its outlines, and its area on the screen.
#include "components/ImageComponent.h"

#include "components/RustCanvas.h"
#include "es_rust_picture.h"
#include "Settings.h"

#include <algorithm>

void ImageComponent::updateRoundCorners()
{
	const bool supports = mPicture->roundCorners > 0 && Renderer::shaderSupportsCornerSize(mCustomShader.path);
	es_picture_update_cut(state(), es_round_corners_cut(mPicture->roundCorners, supports));
}

void ImageComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	watchTextureLoading();   // Required when hosted in a grid/list

	EsWidgetCanvas canvas = rustCanvas(this);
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
