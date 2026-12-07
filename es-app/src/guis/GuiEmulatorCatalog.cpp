#include "guis/GuiEmulatorCatalog.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "components/ButtonComponent.h"
#include "components/WebImageComponent.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSettings.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#define WINDOW_WIDTH (float)Math::min(Renderer::getScreenHeight() * 1.125f, Renderer::getScreenWidth() * 0.90f)
#define ICON_DOWNLOAD _U(" ")

using namespace catalog;

namespace
{
	struct LoadResult
	{
		std::optional<Catalog> catalog;
		Installed installed;
		std::string error;
	};
}   // namespace

GuiEmulatorCatalog::GuiEmulatorCatalog(Window* window)
    : GuiComponent(window), mReload(RELOAD_CATALOG), mTab(TAB_STANDALONE), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 4))
{
	addChild(&mBackground);
	addChild(&mGrid);

	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(1, 5));

	mTitle = std::make_shared<TextComponent>(mWindow, _("EMULATOR CATALOG"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mSubtitle = std::make_shared<TextComponent>(mWindow, _("SELECT EMULATORS AND CORES TO INSTALL/REMOVE"), theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	mHeaderGrid->setEntry(mTitle, Vector2i(0, 1), false, true);
	mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 3), false, true);
	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true);

	mTabs = std::make_shared<ComponentTab>(mWindow);
	mTabs->addTab(_("STANDALONE EMULATORS"));
	mTabs->addTab(_("RETROARCH CORES"));
	mTabs->setCursorChangedCallback([&](const CursorState& /*state*/)
	    {
		if (mTab != mTabs->getCursorIndex())
		{
			mTab = mTabs->getCursorIndex();
			mReload = RELOAD_LIST;
		} });
	mGrid.setEntry(mTabs, Vector2i(0, 1), false, true, Vector2i(1, 1), GridFlags::BORDER_BOTTOM);

	mList = std::make_shared<ComponentList>(mWindow);
	mList->setUpdateType(ComponentListFlags::UpdateType::UPDATE_ALWAYS);
	mGrid.setEntry(mList, Vector2i(0, 2), true, true);

	std::vector<std::shared_ptr<ButtonComponent>> buttons;
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("BACK"), _("BACK"), [this]
	    { delete this; }));
	mButtonGrid = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		if (config->isMappedLike("down", input)) { mGrid.setCursorTo(mList); mList->setCursorIndex(0); return true; }
		if (config->isMappedLike("up", input)) { mList->setCursorIndex(mList->size() - 1); mGrid.moveCursor(Vector2i(0, 1)); return true; }
		return false; });

	centerWindow();

	ContentInstaller::RegisterNotify(this);
}

GuiEmulatorCatalog::~GuiEmulatorCatalog()
{
	ContentInstaller::UnregisterNotify(this);
}

void GuiEmulatorCatalog::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
	mGrid.setSize(mSize);

	const float titleHeight = mTitle->getFont()->getLetterHeight();
	const float subtitleHeight = mSubtitle->getFont()->getLetterHeight();
	const float titleSubtitleSpacing = mSize.y() * 0.03f;

	mGrid.setRowHeight(0, titleHeight + titleSubtitleSpacing + subtitleHeight + (Renderer::getScreenHeight() * 0.05f));
	mGrid.setRowHeight(1, titleHeight * 2);
	mGrid.setRowHeight(3, mButtonGrid->getSize().y());

	mHeaderGrid->setRowHeight(1, titleHeight);
	mHeaderGrid->setRowHeight(2, titleSubtitleSpacing);
	mHeaderGrid->setRowHeight(3, subtitleHeight);
}

void GuiEmulatorCatalog::centerWindow()
{
	if (Renderer::ScreenSettings::fullScreenMenus())
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
		setSize(WINDOW_WIDTH, Renderer::getScreenHeight() * 0.875f);

	setPosition((Renderer::getScreenWidth() - getSize().x()) / 2, (Renderer::getScreenHeight() - getSize().y()) / 2);
}

void GuiEmulatorCatalog::OnContentInstalled(int contentType, std::string /*contentName*/, bool /*success*/)
{
	if (contentType >= ContentInstaller::CONTENT_EMULATOR_INSTALL && contentType <= ContentInstaller::CONTENT_CORE_UNINSTALL)
		mReload = RELOAD_INSTALLED;
}

void GuiEmulatorCatalog::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mReload == RELOAD_NONE)
		return;

	int reload = mReload;
	mReload = RELOAD_NONE;

	if (reload == RELOAD_CATALOG)
		loadCatalogAsync();
	else
	{
		if (reload == RELOAD_INSTALLED)
			mInstalled = CatalogInstaller::loadInstalled();

		loadList();
	}
}

void GuiEmulatorCatalog::loadCatalogAsync()
{
	mWindow->pushGui(new GuiLoading<LoadResult>(mWindow, _("PLEASE WAIT"), [](auto /*gui*/)
	    {
			LoadResult result;
			result.catalog = CatalogInstaller::fetchCatalog(&result.error);
			result.installed = CatalogInstaller::loadInstalled();
			return result; }, [this](LoadResult result)
	    {
			mCatalog = std::move(result.catalog);
			mInstalled = std::move(result.installed);
			mError = result.error;
			loadList(); }));
}

bool GuiEmulatorCatalog::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	if (config->isMappedTo("start", input) && input.value != 0)
	{
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();

		return true;
	}

	if (mTabs->input(config, input))
		return true;

	return false;
}

std::vector<HelpPrompt> GuiEmulatorCatalog::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mList->getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
