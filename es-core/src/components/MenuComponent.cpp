#include "components/MenuComponent.h"
#include "components/ButtonComponent.h"
#include "components/MultiLineMenuEntry.h"
#include "TextToSpeech.h"

#include "components/MenuComponentMetrics.h"

MenuComponent::MenuComponent(Window* window,
    const std::string& title, const std::shared_ptr<Font>& titleFont,
    const std::string& subTitle, bool tabbedUI)
    : GuiComponent(window),
      mBackground(window), mGrid(window, Vector2i(1, 4)), mTabIndex(0)
{
	if (tabbedUI)
	{
		// Tabs
		mTabs = std::make_shared<ComponentTab>(mWindow);
		mTabs->setCursorChangedCallback([&](const CursorState& /*state*/)
		    {
				int idx = mTabs->getCursorIndex();
				if (mTabIndex != idx)
				{
					mTabIndex = idx;
					OnTabChanged(idx);					
				} });
	}

	mMaxHeight = 0;

	auto theme = ThemeData::getMenuTheme();

	addChild(&mBackground);
	addChild(&mGrid);

	mGrid.setZIndex(10);

	mBackground.setImagePath(theme->Background.path, false);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);
	mBackground.setZIndex(2);

	// set up title
	mTitle = std::make_shared<TextComponent>(mWindow);
	mTitle->setHorizontalAlignment(ALIGN_CENTER);
	mTitle->setColor(theme->Title.color);   // 0x555555FF

	if (theme->Title.selectorColor != 0x555555FF)
	{
		mTitle->setBackgroundColor(theme->Title.selectorColor);
		mTitle->setRenderBackground(true);
	}

	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(2, 2));
	mHeaderGrid->setColWidthPerc(0, 1);
	mHeaderGrid->setColWidthPerc(1, 0);

	mHeaderGrid->setEntry(mTitle, Vector2i(0, 0), false, true);

	setTitle(title, theme->Title.font);   //  titleFont
	setSubTitle(subTitle);

	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true, Vector2i(1, 1), mTabs == nullptr ? GridFlags::BORDER_BOTTOM : GridFlags::BORDER_NONE);
	// mGrid.setEntry(mTitle, Vector2i(0, 0), false);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		if (config->isMappedLike("down", input)) {
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		}
		if (config->isMappedLike("up", input)) {
			mList->setCursorIndex(mList->size() - 1);
			if (mButtons.size()) {
				mGrid.moveCursor(Vector2i(0, 1));
			}
			else {
				mGrid.setCursorTo(mList);
			}
			return true;
		}
		return false; });

	// set up list which will never change (externally, anyway)
	mList = std::make_shared<ComponentList>(mWindow);

	if (mTabs != nullptr)
		mGrid.setEntry(mTabs, Vector2i(0, 1), false, true, Vector2i(1, 1), GridFlags::BORDER_BOTTOM);

	mGrid.setEntry(mList, Vector2i(0, 2), true);

	updateGrid();
	updateSize();

	mGrid.resetCursor();
}

bool MenuComponent::input(InputConfig* config, Input input)
{
	if (mTabs != nullptr && mTabs->size() && mGrid.getSelectedComponent() != mButtonGrid && (config->isMappedLike("left", input) || config->isMappedLike("right", input)))
	{
		bool ret = mTabs->input(config, input);

		if (input.type != TYPE_HAT || input.value != 0)
			return ret;

		// continue processing if the HAT value was reset to 0
	}

	if (GuiComponent::input(config, input))
		return true;

	return false;
}

void MenuComponent::addTab(const std::string& label, const std::string& value, bool setCursorHere)
{
	if (mTabs != nullptr)
		mTabs->addTab(label, value, setCursorHere);
}

std::vector<HelpPrompt> MenuComponent::getHelpPrompts()
{
	return mGrid.getHelpPrompts();
}

void MenuComponent::onShow()
{
	GuiComponent::onShow();
	// TextToSpeech::getInstance()->say(mTitle->getText());
	getList()->saySelectedLine();
}
