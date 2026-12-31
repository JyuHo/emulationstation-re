#include "guis/GuiInstallerPage.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "guis/InstallerChoices.h"
#include "math/Misc.h"
#include "views/ViewController.h"

GuiInstallerPage::GuiInstallerPage(Window* window, EsInstallKind kind, const std::string& title, const std::string& subtitle, const std::vector<std::string>& tabs)
    : GuiComponent(window), mKind(kind), mReload(EsInstallReload::All), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 4))
{
	addChild(&mBackground);
	addChild(&mGrid);

	const auto& theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	addTitles(title, subtitle);
	addTabs(tabs);
	addList();
	place();

	ContentInstaller::RegisterNotify(this);
}

GuiInstallerPage::~GuiInstallerPage()
{
	ContentInstaller::UnregisterNotify(this);
	mWindow->unregisterPostedFunctions(this);
}

void GuiInstallerPage::addTitles(const std::string& title, const std::string& subtitle)
{
	const auto& theme = ThemeData::getMenuTheme();
	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(1, 5));
	mTitle = std::make_shared<TextComponent>(mWindow, title, theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mSubtitle = std::make_shared<TextComponent>(mWindow, subtitle, theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	mHeaderGrid->setEntry(mTitle, Vector2i(0, 1), false, true);
	mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 3), false, true);
	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true);
}

void GuiInstallerPage::addTabs(const std::vector<std::string>& tabs)
{
	mTabs = std::make_shared<ComponentTab>(mWindow);
	for (const auto& tab : tabs)
		mTabs->addTab(tab);

	mTabs->setCursorChangedCallback([this, shown = size_t{ 0 }](const CursorState& /*state*/) mutable
	    {
		if (es_installer_tab_changed(&shown, mTabs->getCursorIndex()))
			mReload = EsInstallReload::List; });
	mGrid.setEntry(mTabs, Vector2i(0, 1), false, true, Vector2i(1, 1), GridFlags::BORDER_BOTTOM);
}

void GuiInstallerPage::addList()
{
	mList = std::make_shared<ComponentList>(mWindow);
	mList->setUpdateType(ComponentListFlags::UpdateType::UPDATE_ALWAYS);
	mGrid.setEntry(mList, Vector2i(0, 2), true, true);

	const auto back = std::make_shared<ButtonComponent>(mWindow, _("BACK"), _("BACK"), [this]
	    { delete this; });
	mButtonGrid = makeButtonGrid(mWindow, { back });
	mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		switch (es_installer_list_key(config->isMappedLike("down", input), config->isMappedLike("up", input)))
		{
		case EsInstallListKey::Down:
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		case EsInstallListKey::Up:
			mList->setCursorIndex(mList->size() - 1);
			mGrid.moveCursor(Vector2i(0, 1));
			return true;
		default:
			return false;
		} });
}

void GuiInstallerPage::place()
{
	const float width = Renderer::getScreenWidth();
	const float height = Renderer::getScreenHeight();
	const EsInstallPlacement place = es_installer_page_placement(width, height, Renderer::ScreenSettings::fullScreenMenus());
	setSize(place.width, place.height);
	setPosition(place.x, place.y);
}

void GuiInstallerPage::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
	mGrid.setSize(mSize);

	const float title = mTitle->getFont()->getLetterHeight();
	const float subtitle = mSubtitle->getFont()->getLetterHeight();
	const EsInstallPageHeights heights = es_installer_page_heights(mSize.y(), Renderer::getScreenHeight(), title, subtitle, mButtonGrid->getSize().y());

	mGrid.setRowHeight(0, heights.row0);
	mGrid.setRowHeight(1, heights.row1);
	mGrid.setRowHeight(3, heights.row3);

	mHeaderGrid->setRowHeight(1, heights.headerTitle);
	mHeaderGrid->setRowHeight(2, heights.headerSpace);
	mHeaderGrid->setRowHeight(3, heights.headerSubtitle);
}

void GuiInstallerPage::OnContentInstalled(int contentType, std::string contentName, bool success)
{
	mWindow->postToUiThread([this, contentType, contentName, success]
	    {
		if (!isMine(contentType))
			return;

		refresh();
		if (success)
			onInstalled(contentName); },
	    this);
}

void GuiInstallerPage::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	const EsInstallReload reload = mReload;
	mReload = EsInstallReload::None;

	switch (es_installer_reload_step(reload))
	{
	case EsInstallReloadStep::Download:
		download();
		break;
	case EsInstallReloadStep::ReadInstalledAndShow:
		readInstalled();
		showItems();
		break;
	case EsInstallReloadStep::Show:
		showItems();
		break;
	default:
		break;
	}
}

void GuiInstallerPage::showItems()
{
	const int cursor = mList->getCursorIndex();
	mList->clear();

	const auto items = getItems(mTabs->getCursorIndex());
	for (int place = 0; const auto& item : items)
	{
		ComponentListRow row;
		row.addElement(std::make_shared<InstallerRow>(mWindow, mKind, item), true);
		if (!item.isPending)
			row.makeAcceptInputHandler([this, item]
			    { open(mTabs->getCursorIndex(), item); });
		mList->addRow(row, place++ == cursor);
	}

	if (items.empty())
	{
		const auto& theme = ThemeData::getMenuTheme();
		ComponentListRow row;
		row.selectable = false;
		row.addElement(std::make_shared<TextComponent>(mWindow, getEmptyText(), theme->TextSmall.font, theme->Text.color, ALIGN_CENTER), true);
		mList->addRow(row, false, false);
	}

	place();
}

void GuiInstallerPage::enqueue(ContentInstaller::ContentType type, const std::string& id, const std::string& name)
{
	enqueueInstall(mWindow, type, id, name);
	refresh();
}

bool GuiInstallerPage::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	if (input.value != 0 && config->isMappedTo("start", input))
	{
		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();

		return true;
	}

	return mTabs->input(config, input);
}

std::vector<HelpPrompt> GuiInstallerPage::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mList->getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
