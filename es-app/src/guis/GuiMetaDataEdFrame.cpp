#include "guis/GuiMetaDataEd.h"

#include "Paths.h"
#include "components/ComponentList.h"
#include "components/MenuComponent.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "ThemeData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

// Draws the modal frame, its header and the empty metadata list. The rows are
// appended later by buildRows().
void GuiMetaDataEd::setupFrame()
{
	const auto& theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);   // ":/frame.png"
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	addChild(&mBackground);
	addChild(&mGrid);

	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(1, 5));

	mTitle = std::make_shared<TextComponent>(mWindow, _("EDIT METADATA"), theme->Title.font, theme->Title.color, ALIGN_CENTER);

	// Prefer a path relative to the system root; fall back to the file name when
	// the game lives outside it.
	std::string subTitle;
	es_metadata_subtitle(Utils::RustText::view(mScraperParams.game->getPath()),
	    Utils::RustText::view(mScraperParams.game->getSourceFileData()->getSystem()->getRootFolder()->getPath()), Utils::RustText::view(Paths::getHomePath()), &subTitle,
	    Utils::RustText::append);

	mSubtitle = std::make_shared<TextComponent>(mWindow, subTitle, theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);

	mHeaderGrid->setEntry(mTitle, Vector2i(0, 1), false, true);
	mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 3), false, true);

	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true, Vector2i(1, 1), GridFlags::BORDER_BOTTOM);

	mList = std::make_shared<ComponentList>(mWindow);
	mGrid.setEntry(mList, Vector2i(0, 1), true, true);
}

// The header and button rows keep their natural height; the list takes the
// remaining space.
void GuiMetaDataEd::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mGrid.setSize(mSize);

	const float titleHeight = mTitle->getFont()->getLetterHeight();
	const float subtitleHeight = mSubtitle->getFont()->getLetterHeight();
	const float titleSubtitleSpacing = mSize.y() * 0.03f;

	mGrid.setRowHeightPerc(0, (titleHeight + titleSubtitleSpacing + subtitleHeight + TITLE_VERT_PADDING) / mSize.y());
	mGrid.setRowHeightPerc(2, mButtons->getSize().y() / mSize.y());

	mHeaderGrid->setRowHeightPerc(1, titleHeight / mHeaderGrid->getSize().y());
	mHeaderGrid->setRowHeightPerc(2, titleSubtitleSpacing / mHeaderGrid->getSize().y());
	mHeaderGrid->setRowHeightPerc(3, subtitleHeight / mHeaderGrid->getSize().y());
}

void GuiMetaDataEd::centerWindow()
{
	// Full-screen menus use the whole surface; other modes keep a margin so the
	// list still looks like a modal dialog.
	if (Renderer::ScreenSettings::fullScreenMenus())
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
	{
		float width = (float)Math::min((int)Renderer::getScreenHeight(), (int)(Renderer::getScreenWidth() * 0.90f));
		setSize(width, Renderer::getScreenHeight() * 0.82f);
	}

	setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
}
