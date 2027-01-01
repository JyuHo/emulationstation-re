#include "guis/GuiSettings.h"

#include "views/ViewController.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiMsgBox.h"
#include "components/SwitchComponent.h"
#include "components/OptionListComponent.h"
#include "es_rust_ui_layout.h"

GuiSettings::GuiSettings(Window* window, const std::string& title, bool tabbedUI) : GuiSettings(window, title, "", nullptr, false, tabbedUI) { }

GuiSettings::GuiSettings(Window* window, 
	const std::string& title,
	const std::string& customButton,
	const std::function<void(GuiSettings*)>& func,
	bool animate,
	bool tabbedUI) : GuiComponent(window), mMenu(window, title, Font::get(FONT_SIZE_LARGE), "", tabbedUI)
{
	addChild(&mMenu);

	if (tabbedUI)
		mMenu.setOnTabIndexChanged([this] { OnTabChanged(mMenu.getTabIndex()); });

	mCloseButton = "start";

	if (!customButton.empty() && func != nullptr && customButton != "-----")
		mMenu.addButton(customButton, customButton, [this, func] { func(this); });

	if (customButton != "-----")
		mMenu.addButton(_("BACK"), _("go back"), [this] { close(); });

	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	
	if (animate)
	{
		if (Renderer::ScreenSettings::fullScreenMenus())
		{
			const EsUiPlacement place = es_ui_menu_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mMenu.getSize().x(), mMenu.getSize().y(), true);
			mMenu.setPosition(place.x, place.y);
		}
		else
		{
			const EsUiSlide slide = es_ui_menu_slide(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mMenu.getSize().x(), mMenu.getSize().y(), false);
			mMenu.animateTo(Vector2f(slide.fromX, slide.fromY), Vector2f(slide.toX, slide.toY));
		}
	}
	else
	{
		const EsUiPlacement place = es_ui_menu_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), mMenu.getSize().x(), mMenu.getSize().y(),
		    Renderer::ScreenSettings::fullScreenMenus());
		mMenu.setPosition(place.x, place.y);
	}	
}

void GuiSettings::setOnTabIndexChanged(const std::function<void()>& callback)
{
	mMenu.setOnTabIndexChanged(callback);
}

int GuiSettings::getTabIndex()
{
	return mMenu.getTabIndex();
}

GuiSettings::~GuiSettings()
{
	mWindow->unregisterPostedFunctions(this);   // see replaceWith
}

void GuiSettings::replaceWith(const std::function<void()>& open)
{
	mWindow->unregisterPostedFunctions(this);
	mWindow->postToUiThread([this, open]
	    {
		save();
		delete this;
		open(); }, this);
}

void GuiSettings::close()
{
	save();

	if (mOnFinalizeFunc != nullptr)
		mOnFinalizeFunc();

	delete this;
}

void GuiSettings::save()
{
	if (!mDoSave)
		return;

	if(!mSaveFuncs.size())
		return;

	for(auto it = mSaveFuncs.cbegin(); it != mSaveFuncs.cend(); it++)
		(*it)();

	Settings::getInstance()->saveFile();
	SystemConf::getInstance()->saveSystemConf();
}

bool GuiSettings::input(InputConfig* config, Input input)
{
	if(config->isMappedTo(BUTTON_BACK, input) && input.value != 0)
	{
		close();
		return true;
	}

	if(config->isMappedTo(mCloseButton, input) && input.value != 0)
	{
		// close everything
		Window* window = mWindow;
		while(window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();
		return true;
	}
	
	return GuiComponent::input(config, input);
}

HelpStyle GuiSettings::getHelpStyle()
{
	HelpStyle style = HelpStyle();

	if (ViewController::get()->getState().getSystem() != nullptr)
		style.applyTheme(ViewController::get()->getState().getSystem()->getTheme(), "system");

	return style;
}

std::vector<HelpPrompt> GuiSettings::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mMenu.getHelpPrompts();

	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK"), [&] { close(); }));
	prompts.push_back(HelpPrompt(mCloseButton, _("CLOSE"), [&] 
	{ 
		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui(); 
	}));

	return prompts;
}

bool GuiSettings::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mMenu.isMouseOver())
	{
		delete this;
		return true;
	}

	return (button == 1);
}
