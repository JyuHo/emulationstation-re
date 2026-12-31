#include "components/ComponentTab.h"

#include "ThemeData.h"
#include "components/RustCanvas.h"
#include "es_rust_core_components_a.h"

// Drawing for the tab strip: the tabs, the bar of the selected one that Rust
// draws over them, then the text of the selected one and the separators. The
// place that Rust gives already includes the move that keeps it on the screen.
void ComponentTab::render(const Transform4x4f& parentTrans)
{
	const auto& theme = ThemeData::getMenuTheme();
	const EsStripStyle style = { theme->Text.selectorColor, theme->Text.selectorColor, theme->Background.color, theme->Text.separatorColor, 0,
		theme->Text.selectorGradientType };
	updateTabs();
	es_strip_set_style(state(), &style);

	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f trans;
	if (!es_widget_render(state(), rustNumbers(parentTrans), &canvas, &trans.r0().x()))
		return;

	std::vector<GuiComponent*> drawAfterCursor;

	int32_t seen[2];
	es_strip_seen(state(), seen);
	for (int32_t i = seen[0]; i < seen[1]; i++)
	{
		for (const auto& element : mEntries.at(i).data.elements)
		{
			if (es_components_tab_uses_normal_color(i, mCursor, element.invert_when_selected))
			{
				element.component->setColor(theme->Text.color);
				element.component->render(trans);
			}
			else
				drawAfterCursor.push_back(element.component.get());
		}
	}

	es_strip_render_selector(state(), rustNumbers(trans), &canvas);

	for (const auto& element : mEntries.at(mCursor).data.elements)
	{
		element.component->setColor(theme->Title.color);
		drawAfterCursor.push_back(element.component.get());
	}

	for (const auto& component : drawAfterCursor)
		component->render(trans);

	es_widget_render_over(state(), rustNumbers(trans), &canvas);
}
