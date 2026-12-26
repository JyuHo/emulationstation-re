// What Rust cannot do yet to draw a TextComponent: its font, and the calls to the renderer.
#include "components/TextComponent.h"

#include "components/RustCanvas.h"
#include "es_rust_label.h"
#include "Settings.h"

namespace
{
	TextComponent* textOf(void* component)
	{
		return static_cast<TextComponent*>(static_cast<RustComponent*>(component));
	}
}   // namespace

const EsTextCanvas TextComponent::TEXT_CANVAS = {
	.size = [](void* component, float* out)
	{
		TextComponent* text = textOf(component);
		if (text->mTextCache == nullptr && text->mFont != nullptr && !text->mText.empty())
		{
			text->buildTextCache();
			text->onColorChanged();
		}
		if (text->mTextCache == nullptr || text->mFont == nullptr)
			return false;

		const Vector2f& size = text->mTextCache->metrics.size;
		out[0] = size.x();
		out[1] = size.y();
		out[2] = text->mFont->getHeight(text->mOptions->lineSpacing);
		return true; },
	.draw = [](void* component, const float* transform, const int32_t* scroll)
	{ textOf(component)->drawText(transform, scroll); },
	.reflection = [](void* component, const uint32_t* colors)
	{
		const TextComponent* text = textOf(component);
		text->mFont->renderGradientTextCache(text->mTextCache.get(), Renderer::convertColor(colors[1]), Renderer::convertColor(colors[0])); },
	.pushArea = [](void*, EsRect area)
	{ Renderer::pushClipRect(area.x, area.y, area.width, area.height); },
	.popArea = [](void*)
	{ Renderer::popClipRect(); },
};

void TextComponent::render(const Transform4x4f& parentTrans)
{
	mOptions->isExtra = mExtraType == ExtraType::EXTRACHILDREN;

	EsWidgetCanvas canvas = rustCanvas(this);
	canvas.text = &TEXT_CANVAS;
	canvas.clip = [](void* component, bool isOn)
	{ isOn ? textOf(component)->beginCustomClipRect() : textOf(component)->endCustomClipRect(); };
	canvas.outline = [](void* component, const float* transform, const float* area, bool isTarget)
	{ textOf(component)->drawOutline(transform, area, isTarget); };

	Transform4x4f parent = parentTrans;
	Transform4x4f place;
	if (!es_widget_render(state(), &parent.r0().x(), &canvas, &place.r0().x()))
		return;

	renderChildren(place);
	es_widget_render_over(state(), &place.r0().x(), &canvas);
}

void TextComponent::drawText(const float* transform, const int* scroll)
{
	Renderer::ShaderInfo shader;
	if (scroll != nullptr)
	{
		shader.path = ":/shaders/vscrolleffect.glsl";
		shader.parameters["s_offset"] = std::to_string((float)scroll[0]);
		shader.parameters["s_height"] = std::to_string(scroll[1]);
		shader.parameters["s_forcetop"] = "4";
		shader.parameters["s_forcebottom"] = "4";
	}
	mTextCache->setCustomShader(scroll != nullptr ? &shader : nullptr);

	Vector2f glowOffset(mOptions->glowOffset[0], mOptions->glowOffset[1]);
	mFont->renderTextCacheEx(mTextCache.get(), rustTransform(transform), mOptions->glowSize, mOptions->glowColor, glowOffset, getOpacity());
}

// To find the mistakes of a theme: the box that the text is aligned in, then the text
void TextComponent::drawOutline(const float* transform, const float* area, bool isTarget)
{
	if (!Settings::DebugText() && (isTarget || !Settings::DebugMouse() || !mIsMouseOver))
		return;

	Renderer::setMatrix(rustTransform(transform));
	const unsigned int color = isTarget ? 0x00000033 : 0xFF000033;
	Renderer::drawRect(area[0], area[1], area[2], area[3], color, color);
}
