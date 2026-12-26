#include "components/ComponentList.h"

#include "Settings.h"
#include "ThemeData.h"
#include "components/RustCanvas.h"
#include "components/TextComponent.h"

// Rust draws the bar of the selected row behind the components, and the separators over them
void ComponentList::render(const Transform4x4f& parentTrans)
{
	const auto& theme = ThemeData::getMenuTheme();
	const EsStripStyle style = { theme->Text.selectorColor, theme->Text.selectorGradientColor, theme->Background.color, theme->Text.separatorColor,
		theme->Group.separatorColor, theme->Text.selectorGradientType };
	updateRows();
	es_strip_set_style(state(), &style);

	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f place;
	if (!es_widget_render(state(), rustNumbers(parentTrans), &canvas, &place.r0().x()))
		return;

	renderRows(place);
	es_widget_render_over(state(), rustNumbers(place), &canvas);

	if (mScrollbar.isEnabled())
	{
		mScrollbar.setContainerBounds(getPosition(), getSize());
		mScrollbar.setRange(0, es_strip_total(state()), mSize.y());
		mScrollbar.setScrollPosition(es_strip_camera(state()));
		mScrollbar.render(parentTrans);
	}
}

// The texts come after all the other components
void ComponentList::renderRows(const Transform4x4f& trans)
{
	const auto& theme = ThemeData::getMenuTheme();
	const unsigned int colors[] = { theme->Text.color, theme->Text.selectedColor, theme->Group.color, 0xFFFF00FF };   // as EsRowLook
	const bool showsMouse = Settings::DebugMouse();

	int32_t seen[2];
	es_strip_seen(state(), seen);
	std::vector<GuiComponent*> texts;
	for (int32_t i = seen[0]; i < seen[1]; i++)
	{
		const unsigned int color = colors[es_strip_look(state(), i, showsMouse)];
		for (auto& element : mEntries.at(i).data.elements)
		{
			element.component->setColor(color);

			if (element.component->isKindOf<TextComponent>())
				texts.push_back(element.component.get());
			else
				element.component->render(trans);
		}
	}

	for (auto text : texts)
		text->render(trans);
}
