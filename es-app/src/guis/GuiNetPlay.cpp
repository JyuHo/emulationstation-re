#include "GuiNetPlay.h"
#include "Window.h"
#include <string>
#include <future>
#include <fcntl.h>
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "HttpReq.h"
#include "AsyncHandle.h"
#include "guis/GuiMsgBox.h"
#include "SystemData.h"
#include "FileData.h"
#include "ThemeData.h"
#include "components/MenuComponent.h"
#include "components/ButtonComponent.h"
#include "views/ViewController.h"
#include "guis/GuiSettings.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

#include "animations/LambdaAnimation.h"

#include "utils/Sockets.h"
#include "es_rust_netplay_page.h"

// The screen is a fullscreen menu with the lobby list and two buttons; a refresh keeps the same
// object and fills the list again.
GuiNetPlay::GuiNetPlay(Window* window)
    : GuiComponent(window),
      mLanSocket(-1),
      mLanTime(0),
      mBackground(window, ":/frame.png"),
      mGrid(window, Vector2i(1, 3)),
      mList(nullptr),
      mBusyAnim(window),
      mIsRead(false),
      mIsClosed(false)
{	
	addChild(&mBackground);
	addChild(&mGrid);

	// Form background
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path); // ":/frame.png"
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	// Title

	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(1, 5));

	mTitle = std::make_shared<TextComponent>(mWindow, _("CONNECT TO NETPLAY"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mSubtitle = std::make_shared<TextComponent>(mWindow, _("Select a game lobby to join"), theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	
	mHeaderGrid->setEntry(mTitle, Vector2i(0, 1), false, true);
	mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 3), false, true);

	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true);
	// Lobby Entries List
	mList = std::make_shared<ComponentList>(mWindow);
	mGrid.setEntry(mList, Vector2i(0, 1), true, true, Vector2i(1, 1), GridFlags::BORDER_TOP);

	// Buttons
	std::vector< std::shared_ptr<ButtonComponent> > buttons;
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("REFRESH"), _("REFRESH"), [this] { startRequest(); }));
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CLOSE"), _("CLOSE"), [this] { delete this; }));

	mButtonGrid = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 2), true, false, Vector2i(1,1), GridFlags::BORDER_TOP);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool 
	{
		if (config->isMappedLike("down", input)) {
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		}
		if (config->isMappedLike("up", input)) {
			mList->setCursorIndex(mList->size() - 1);
			mGrid.moveCursor(Vector2i(0, 1));
			return true;
		}
		return false;
	});

	// Position & Size
	const EsNetplayPlacement place = es_netplay_page_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::ScreenSettings::fullScreenMenus());
	setSize(place.width, place.height);
	setPosition(place.x, place.y);

	// Loading
    mBusyAnim.setSize(Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight()));
	mBusyAnim.setText(_("PLEASE WAIT"));
	startRequest();
}

GuiNetPlay::~GuiNetPlay()
{
	mIsClosed = true;
	waitForReading();

	if (mLanSocket >= 0)
		Sockets::close(mLanSocket);
}

void GuiNetPlay::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
	
	mGrid.setSize(mSize);

	const EsNetplayRows rows = es_netplay_page_rows(mSize.y(), Renderer::getScreenHeight(), mTitle->getFont()->getLetterHeight(), mSubtitle->getFont()->getLetterHeight(), mButtonGrid->getSize().y());
	mGrid.setRowHeight(0, rows.row0);
	mGrid.setRowHeight(2, rows.row2);

	mHeaderGrid->setRowHeight(1, rows.headerTitle);
	mHeaderGrid->setRowHeight(2, rows.headerSpace);
	mHeaderGrid->setRowHeight(3, rows.headerSubtitle);
}

bool GuiNetPlay::input(InputConfig* config, Input input)
{
	if (config->isMappedTo(BUTTON_BACK, input) && input.value != 0)
	{
		delete this;
		return true;
	}

	return GuiComponent::input(config, input);
}

std::vector<HelpPrompt> GuiNetPlay::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mGrid.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt(BUTTON_OK, _("LAUNCH")));
	return prompts;
}

void GuiNetPlay::render(const Transform4x4f &parentTrans) 
{
	GuiComponent::render(parentTrans);

	if (mLobbyRequest)
		mBusyAnim.render(parentTrans);
}

bool GuiNetPlay::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult) pResult->push_back(this); // Always return this as it's a fake fullscreen, so we always have click events
	GuiComponent::hitTest(x, y, parentTransform, pResult);
	return true;
}

bool GuiNetPlay::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mBackground.isMouseOver())
	{
		delete this;
		return true;
	}

	return (button == 1);
}