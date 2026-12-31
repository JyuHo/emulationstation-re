#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiKeyMappingEditorMetrics.h"
#include "components/MenuComponent.h"
#include "renderers/Renderer.h"
#include "es_rust_ui_more.h"

void GuiKeyMappingEditor::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mGrid.setSize(mSize);

	const float titleHeight = mTitle->getFont()->getLetterHeight();
	const float subtitleHeight = mSubtitle->getFont()->getLetterHeight();
	const EsKeyPageRows rows = es_key_page_rows(Renderer::getScreenHeight(), mSize.y(), titleHeight, subtitleHeight,
	    mTabs->size() != 0, mButtonGrid->getSize().y());

	mGrid.setRowHeight(0, rows.first);
	mGrid.setRowHeight(1, rows.tabs);
	mGrid.setRowHeight(3, rows.buttons);

	mHeaderGrid->setRowHeight(1, rows.title);
	mHeaderGrid->setRowHeight(2, rows.spacing);
	mHeaderGrid->setRowHeight(3, rows.subtitle);
}

void GuiKeyMappingEditor::centerWindow()
{
	const EsKeyPage page = es_key_page(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::ScreenSettings::fullScreenMenus());
	setSize(page.width, page.height);
	setPosition(page.x, page.y);
}
