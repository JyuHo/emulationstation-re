// What Rust cannot do yet to draw a field: its letters.
#include "components/TextEditComponent.h"

#include "components/RustCanvas.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"

const EsTextCanvas TextEditComponent::TEXT_CANVAS = {
	// a field does not ask these two
	.size = [](void*, float*)
	{ return false; },
	.draw = [](void* component, const float* /*transform*/, const int32_t* /*scroll*/)
	{
		const auto* field = static_cast<TextEditComponent*>(static_cast<RustComponent*>(component));
		if (field->mTextCache != nullptr)
			field->mFont->renderTextCache(field->mTextCache.get()); },
	.reflection = [](void*, const uint32_t*) {},
};

void TextEditComponent::render(const Transform4x4f& parentTrans)
{
	EsWidgetCanvas canvas = rustCanvas(this);
	canvas.text = &TEXT_CANVAS;

	Transform4x4f parent = parentTrans;
	Transform4x4f place;
	if (!es_widget_render(state(), &parent.r0().x(), &canvas, &place.r0().x()))
		return;

	renderChildren(place);
	es_widget_render_over(state(), &place.r0().x(), &canvas);
}
