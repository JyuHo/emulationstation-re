#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiKeyMappingEditorMetrics.h"
#include "components/MenuComponent.h"
#include "renderers/Renderer.h"

void GuiKeyMappingEditor::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mGrid.setSize(mSize);

	const float titleHeight = mTitle->getFont()->getLetterHeight();
	const float subtitleHeight = mSubtitle->getFont()->getLetterHeight();
	const float titleSubtitleSpacing = mSize.y() * 0.03f;

	mGrid.setRowHeight(0, titleHeight + titleSubtitleSpacing + subtitleHeight + TITLE_VERT_PADDING);

	if (mTabs->size() == 0)
		mGrid.setRowHeight(1, 0.00001f);
	else
		mGrid.setRowHeight(1, titleHeight + titleSubtitleSpacing);

	mGrid.setRowHeight(3, mButtonGrid->getSize().y());

	mHeaderGrid->setRowHeight(1, titleHeight);
	mHeaderGrid->setRowHeight(2, titleSubtitleSpacing);
	mHeaderGrid->setRowHeight(3, subtitleHeight);
}

void GuiKeyMappingEditor::centerWindow()
{
	if (Renderer::ScreenSettings::fullScreenMenus())
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
		setSize(WINDOW_WIDTH, Renderer::getScreenHeight() * 0.875f);

	setPosition((Renderer::getScreenWidth() - getSize().x()) / 2, (Renderer::getScreenHeight() - getSize().y()) / 2);
}
