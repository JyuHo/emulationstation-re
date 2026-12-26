#include "components/RustComponent.h"

#include "components/RustCanvas.h"

void RustComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);
	es_widget_update(state(), deltaTime);
}

void RustComponent::render(const Transform4x4f& parentTrans)
{
	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f parent = parentTrans;
	Transform4x4f place;
	if (!es_widget_render(state(), &parent.r0().x(), &canvas, &place.r0().x()))
		return;

	renderChildren(place);
	es_widget_render_over(state(), &place.r0().x(), &canvas);
}
