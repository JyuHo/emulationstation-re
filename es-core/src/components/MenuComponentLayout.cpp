#include "components/MenuComponent.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"
#include "components/MenuScreen.h"
#include "math/Misc.h"

float MenuComponent::getButtonGridHeight() const
{
	const auto& menuTheme = ThemeData::getMenuTheme();
	return mButtonGrid ? mButtonGrid->getSize().y() : es_menu_no_buttons(menuScreen(), menuTheme->Text.font->getHeight());
}

// The menu shows the rows that fit between its title and its buttons.
void MenuComponent::updateSize()
{
	// GPI
	if (Renderer::ScreenSettings::fullScreenMenus())
	{
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		return;
	}

	std::vector<float> rows(mList->size());
	for (int i = 0; i < mList->size(); i++)
		rows[i] = mList->getRowHeight(i);

	const float tabs = mTabs != nullptr && mTabs->size() ? mTabs->getSize().y() : 0;
	const EsMenuAround around = { getTitleHeight(), tabs, getButtonGridHeight(), mMaxHeight };
	float size[2];
	es_menu_size(menuScreen(), &around, { rows.data(), rows.size() }, &size);
	setSize(size[0], size[1]);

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
	mGrid.setRowHeight(0, getTitleHeight(), false);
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
		mTitleImage->setPosition(getPosition().x() + mSize.x() / 2.0f, getPosition().y() + getTitleHeight() / 2.0f);
		mTitleImage->setMaxSize(mSize.x() * 0.85f, getTitleHeight());
	}
}
