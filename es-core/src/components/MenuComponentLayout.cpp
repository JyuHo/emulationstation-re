#include "components/MenuComponent.h"
#include "renderers/Renderer.h"

// The menu shows the rows that fit between its title and its buttons.
void MenuComponent::updateSize()
{
	if (mList == nullptr)   // the menu is not ready
		return;

	std::vector<float> rows(mList->size());
	for (int i = 0; i < mList->size(); i++)
		rows[i] = mList->getRowHeight(i);

	float size[2];
	es_menu_size(rustMenu(), { rows.data(), rows.size() }, &size);
	setSize(size[0], size[1]);

	if (Renderer::ScreenSettings::fullScreenMenus())
		return;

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
	const EsMenuRows rows = es_menu_rows(rustMenu());
	mGrid.setRowHeight(0, rows.title, false);
	mGrid.setRowHeight(3, rows.buttons, false);
	mGrid.setRowHeight(1, rows.tabs);

	mGrid.setSize(mSize);

	// Fix size if the Title Image replaces the title
	if (mTitleImage != nullptr && (mTitle == nullptr || !mTitle->isVisible()))
	{
		mTitleImage->setOrigin(0.5f, 0.5f);
		float middle[2];
		es_menu_picture_place(rustMenu(), &middle);   // the subtitle may have another height now
		mTitleImage->setPosition(middle[0], middle[1]);
		const EsMenuHeader header = es_menu_header(state(), ES_MENU_PICTURE_INSTEAD);
		mTitleImage->setMaxSize(header.picture[0], header.picture[1]);
	}
}
