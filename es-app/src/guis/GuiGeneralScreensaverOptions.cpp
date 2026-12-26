// Screensaver settings shared by the three pages: this file builds the common entries (delay,
// behaviour, music) and the row helpers. The behaviour pages live in the Video and Slideshow files,
// which the constructor calls when the selected behaviour needs them.
#include "guis/GuiGeneralScreensaverOptions.h"

#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiMsgBox.h"
#include "Settings.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiFileBrowser.h"

#define fake_gettext_dim			_("dim")
#define fake_gettext_black			_("black")
#define fake_gettext_randomvideo	_("random video")
#define fake_gettext_slideshow		_("slideshow")
#define fake_gettext_suspend		_("suspend")

#define fake_gettext_always			_("always")
#define fake_gettext_start_end		_("start & end")
#define fake_gettext_never			_("never")

#define fake_gettext_none			_("none")
#define fake_gettext_systems		_("systems")
#define fake_gettext_random			_("random")

GuiGeneralScreensaverOptions::GuiGeneralScreensaverOptions(Window* window, int selectItem) : GuiSettings(window, _("SCREENSAVER SETTINGS"))
{
	std::string ssBehavior = Settings::getInstance()->getString("ScreenSaverBehavior");

	mMenu.addGroup(_("SETTINGS"));

	// Screensaver time
	auto ctlTime = std::make_shared<SliderComponent>(mWindow, 0.f, 120.0f, 1.f, "m");
	ctlTime->setValue((float)(Settings::getInstance()->getInt("ScreenSaverTime") / (1000 * 60)));
	addWithLabel(_("START SCREENSAVER AFTER"), ctlTime);
	addSaveFunc([ctlTime]
	{
	    Settings::getInstance()->setInt("ScreenSaverTime", (int)Math::round(ctlTime->getValue()) * (1000 * 60));
	    PowerSaver::updateTimeouts();
	});
	
	// Screensaver behavior
	auto ctlBehavior = std::make_shared< OptionListComponent<std::string> >(mWindow, _("SCREENSAVER TYPE"), false);

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::SUSPEND))
		ctlBehavior->addRange({ "dim", "black", "random video", "slideshow", "suspend" }, ssBehavior);
	else
		ctlBehavior->addRange({ "dim", "black", "random video", "slideshow" }, ssBehavior);

	addWithLabel(_("SCREENSAVER TYPE"), ctlBehavior, selectItem == 1);
	ctlBehavior->setSelectedChangedCallback([this](const std::string& name)
	{
		if (Settings::getInstance()->setString("ScreenSaverBehavior", name))
		{
			PowerSaver::updateTimeouts();

			reopen(1);
		}
	});

	// Screensaver stops music 
	if (Settings::getInstance()->getBool("audio.bgmusic"))
	{
		auto ctlStopMusic = std::make_shared<SwitchComponent>(mWindow);
		ctlStopMusic->setState(Settings::getInstance()->getBool("StopMusicOnScreenSaver"));
		addWithLabel(_("STOP MUSIC ON SCREENSAVER"), ctlStopMusic);
		addSaveFunc([ctlStopMusic] { Settings::getInstance()->setBool("StopMusicOnScreenSaver", ctlStopMusic->getState()); });
	}

	if (ssBehavior == "random video")
		addVideoScreensaverOptions(selectItem);
	else if (ssBehavior == "slideshow")
		addSlideShowScreensaverOptions(selectItem);
}

// Some rows depend on another one: the page is made again when it changes
void GuiGeneralScreensaverOptions::reopen(int selectItem)
{
	replaceWith([window = mWindow, selectItem]
	    { window->pushGui(new GuiGeneralScreensaverOptions(window, selectItem)); });
}

std::shared_ptr<TextComponent> GuiGeneralScreensaverOptions::addEditableTextComponent(const std::string label, std::string value)
{
	auto theme = ThemeData::getMenuTheme();

	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(label), theme->Text.font, theme->Text.color);
	row.addElement(lbl, true); // label

	std::shared_ptr<TextComponent> ed = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.color, ALIGN_RIGHT);
	row.addElement(ed, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	auto updateVal = [ed](const std::string& newVal) { ed->setValue(newVal); }; // ok callback (apply new value to ed)
	row.makeAcceptInputHandler([this, label, ed, updateVal] 
	{
		if (Settings::getInstance()->getBool("UseOSK"))
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, label, ed->getValue(), updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, label, ed->getValue(), updateVal, false));		
	});

	ed->setValue(value);

	mMenu.addRow(row);
	return ed;
}


std::shared_ptr<TextComponent> GuiGeneralScreensaverOptions::addBrowsablePath(const std::string label, std::string value)
{
	auto theme = ThemeData::getMenuTheme();

	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(label), theme->Text.font, theme->Text.color);
	row.addElement(lbl, true); // label

	std::shared_ptr<TextComponent> ed = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.color, ALIGN_RIGHT);
	row.addElement(ed, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	auto updateVal = [ed](const std::string& newVal) 
	{ 
		ed->setValue(newVal); 
	}; // ok callback (apply new value to ed)

	row.makeAcceptInputHandler([this, label, ed, updateVal]
	{
		auto parent = Utils::FileSystem::getParent(ed->getValue());
		mWindow->pushGui(new GuiFileBrowser(mWindow, parent, ed->getValue(), GuiFileBrowser::DIRECTORY, updateVal, label));
	});

	ed->setValue(value);

	mMenu.addRow(row);
	return ed;
}
