#include "guis/GuiMenuInternal.h"

// Small entry points of the main menu that only forward to another screen.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenu::addVersionInfo()
{
	std::string buildDate = (Settings::getInstance()->getBool("Debug") ? std::string("   (" + Utils::String::toUpper(PROGRAM_BUILT_STRING) + ")") : (""));

	const auto& theme = ThemeData::getMenuTheme();

	mVersion = std::make_shared<TextComponent>(mWindow);
	mVersion->setFont(theme->Footer.font);
	mVersion->setColor(theme->Footer.color);

	mVersion->setLineSpacing(0);

	std::string label;

	if (!ApiSystem::getInstance()->getVersion().empty())
	{
		std::string aboutInfo = ApiSystem::getInstance()->getApplicationName() + " V" + ApiSystem::getInstance()->getVersion();
		label = aboutInfo + buildDate;
	}

	if (!label.empty())
	{
		if (Renderer::ScreenSettings::fullScreenMenus())
		{
			mMenu.setSubTitle(label);
			mMenu.addButton(_("BACK"), _("go back"), [&]
			    { delete this; });
		}
		else
		{
			mVersion->setHorizontalAlignment(ALIGN_CENTER);
			mVersion->setVerticalAlignment(ALIGN_CENTER);
			mVersion->setText(label);
			mMenu.setButtonGrid(mVersion);
		}
	}
}

void GuiMenuPages::openScraperSettings()
{
	mWindow->pushGui(new GuiScraperStart(mWindow));
}

void GuiMenuPages::openConfigInput()
{
	Window* window = mWindow;
	window->pushGui(new GuiMsgBox(window, _("ARE YOU SURE YOU WANT TO CONFIGURE THE INPUT?"), _("YES"), [window]
	    { window->pushGui(new GuiDetectDevice(window, false, nullptr)); }, _("NO"), nullptr));
}

void GuiMenuPages::openScreensaverOptions()
{
	mWindow->pushGui(new GuiGeneralScreensaverOptions(mWindow));
}

void GuiMenuPages::openCollectionSystemSettings()
{
	if (ThreadedScraper::isRunning() || ThreadedHasher::isRunning())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("THIS FUNCTION IS DISABLED WHILE THE SCRAPER IS RUNNING")));
		return;
	}

	mWindow->pushGui(new GuiCollectionSystemsOptions(mWindow));
}

class ExitKidModeMsgBox : public GuiSettings
{
  public:
	ExitKidModeMsgBox(Window* window, const std::string& title, const std::string& text)
	    : GuiSettings(window, title)
	{
		addEntry(text);
	}

	bool input(InputConfig* config, Input input) override
	{
		if (UIModeController::getInstance()->listen(config, input))
		{
			// window->pushGui(new GuiMsgBox(window, _("THE USER INTERFACE MODE IS NOW UNLOCKED"), _("OK")));
			return true;
		}

		return GuiComponent::input(config, input);   // NOLINT(bugprone-parent-virtual-call): keep the historical base call
	}
};

void GuiMenuPages::exitKidMode()
{
	if (Settings::getInstance()->getString("UIMode") == "Basic")
		Settings::getInstance()->setString("UIMode", "Full");
	else
		mWindow->pushGui(new ExitKidModeMsgBox(mWindow, _("UNLOCK USER INTERFACE MODE"), _("ENTER THE CODE NOW TO UNLOCK")));
}

void GuiMenuPages::openSystemInformations()
{
	mWindow->pushGui(new GuiSystemInformation(mWindow));
}

void GuiMenuPages::openMultiScreensSettings()
{
	auto s = new GuiSettings(mWindow, _("MULTISCREENS").c_str());
	Window* window = mWindow;

	s->onFinalize([s]
	    {
	  if (s->getVariable("exitreboot") && Settings::getInstance()->getBool("ExitOnRebootRequired"))
	    {
	      Utils::Platform::quitES(Utils::Platform::QuitMode::QUIT);
	      return;
	    } });

	window->pushGui(s);
}

void GuiMenu::openQuitMenu()
{
	GuiMenu::openQuitMenu_static(mWindow);
}

void GuiMenu::editKeyboardMappings(Window* window, IKeyboardMapContainer* mapping, bool editable)
{
	window->pushGui(new GuiKeyMappingEditor(window, mapping, editable));
}
