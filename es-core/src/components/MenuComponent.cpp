#include "components/MenuComponent.h"
#include "components/ButtonComponent.h"
#include "components/MultiLineMenuEntry.h"
#include "TextToSpeech.h"
#include "es_rust_core_components_a.h"

MenuComponent::MenuComponent(Window* window,
    const std::string& title, const std::shared_ptr<Font>& titleFont,
    const std::string& subTitle, bool tabbedUI)
    : RustComponent(window),
      mBackground(window), mGrid(window, Vector2i(1, 4))
{
	es_menu_init(state());

	if (tabbedUI)
	{
		// Tabs
		mTabs = std::make_shared<ComponentTab>(mWindow);
		mTabs->setCursorChangedCallback([this](const CursorState& /*cursor*/)
		    {
			const int index = mTabs->getCursorIndex();
			if (es_menu_set_tab(state(), index))
				OnTabChanged(index); });
	}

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
		switch (es_components_menu_unhandled(config->isMappedLike("down", input), config->isMappedLike("up", input), !mButtons.empty()))
		{
		case ES_COMPONENT_MENU_MOVE_DOWN:
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		case ES_COMPONENT_MENU_MOVE_UP_WITH_BUTTONS:
			mList->setCursorIndex(mList->size() - 1);
			mGrid.moveCursor(Vector2i(0, 1));
			return true;
		case ES_COMPONENT_MENU_MOVE_UP_TO_LIST:
			mList->setCursorIndex(mList->size() - 1);
			mGrid.setCursorTo(mList);
			return true;
		case ES_COMPONENT_MENU_MOVE_NONE:
		default:
			return false;
		} });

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
	if (es_components_menu_tabs_take(mTabs != nullptr, mTabs != nullptr ? mTabs->size() : 0, mGrid.getSelectedComponent() == mButtonGrid,
	        config->isMappedLike("left", input) || config->isMappedLike("right", input)))
	{
		bool ret = mTabs->input(config, input);

		if (es_components_menu_tabs_consume(input.type == TYPE_HAT, input.value))
			return ret;

		// continue processing if the HAT value was reset to 0
	}

	return GuiComponent::input(config, input);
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
