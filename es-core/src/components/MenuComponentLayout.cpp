#include "components/MenuComponent.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"
#include "components/MenuComponentMetrics.h"
#include "math/Misc.h"

float MenuComponent::getButtonGridHeight() const
{
	const auto& menuTheme = ThemeData::getMenuTheme();
	return (mButtonGrid ? mButtonGrid->getSize().y() : menuTheme->Text.font->getHeight() + BUTTON_GRID_VERT_PADDING);
}

// The menu is capped at 75% of the screen (or mMaxHeight) and trims list rows
// from the bottom until the title, the visible rows and the buttons fit.
void MenuComponent::updateSize()
{
	// GPI
	if (Renderer::ScreenSettings::fullScreenMenus())
	{
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		return;
	}

	const float maxHeight = mMaxHeight <= 0 ? Renderer::getScreenHeight() * 0.75f : mMaxHeight;

	float height = TITLE_HEIGHT + mList->getTotalRowHeight() + getButtonGridHeight() + 2;
	if (mTabs != nullptr && mTabs->size())
		height += mTabs->getSize().y();

	if (height > maxHeight)
	{
		height = TITLE_HEIGHT + getButtonGridHeight();
		int i = 0;
		while (i < mList->size())
		{
			float rowHeight = mList->getRowHeight(i);
			if (height + rowHeight < maxHeight)
				height += rowHeight;
			else
				break;
			i++;
		}
	}

	float width = (float)Math::min((int)Renderer::getScreenHeight(), (int)(Renderer::getScreenWidth() * 0.90f));
	setSize(width, height);

	if (mTitleImage != nullptr && mTitle != nullptr && mTitle->isVisible())
	{
		float pad = Renderer::getScreenWidth() * 0.012;
		mTitle->setPadding(Vector4f(pad, 0.0f, pad, 0.0f));
		mTitle->setHorizontalAlignment(ALIGN_LEFT);

		if (mSubtitle != nullptr)
		{
			mSubtitle->setPadding(Vector4f(pad, 0.0f, pad, 0.0f));
			mSubtitle->setHorizontalAlignment(ALIGN_LEFT);
		}
	}
}

void MenuComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	// update grid row/col sizes
	mGrid.setRowHeight(0, TITLE_HEIGHT, false);
	mGrid.setRowHeight(3, getButtonGridHeight(), false);

	if (mTabs == nullptr || mTabs->size() == 0)
		mGrid.setRowHeight(1, 0.00001f);
	else
	{
		const float titleHeight = mTitle->getFont()->getLetterHeight();
		mGrid.setRowHeight(1, titleHeight * 2);
	}

	mGrid.setSize(mSize);

	// Fix size if the Title Image replaces the title
	if (mTitleImage != nullptr && (mTitle == nullptr || !mTitle->isVisible()))
	{
		mTitleImage->setOrigin(0.5f, 0.5f);
		mTitleImage->setPosition(getPosition().x() + mSize.x() / 2.0f, getPosition().y() + TITLE_HEIGHT / 2.0f);
		mTitleImage->setMaxSize(mSize.x() * 0.85f, TITLE_HEIGHT);
	}
}
