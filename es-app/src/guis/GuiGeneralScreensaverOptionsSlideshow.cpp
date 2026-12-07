#include "guis/GuiGeneralScreensaverOptions.h"

#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiFileBrowser.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "PowerSaver.h"
#include "math/Misc.h"

// The slideshow screensaver repeats the same layout with images: timing, game name, date and time,
// decorations and stretch, followed by the custom image folder and filter.
void GuiGeneralScreensaverOptions::addSlideShowScreensaverOptions(int selectItem)
{
	mMenu.addGroup(_("SLIDESHOW SCREENSAVER SETTINGS"));

	const auto& theme = ThemeData::getMenuTheme();

	// image duration (seconds)
	auto sss_image_sec = std::make_shared<SliderComponent>(mWindow, 1.f, 60.f, 1.f, "s");
	sss_image_sec->setValue((float)(Settings::getInstance()->getInt("ScreenSaverSwapImageTimeout") / (1000)));
	addWithLabel(_("IMAGE DURATION (SECS)"), sss_image_sec);
	addSaveFunc([sss_image_sec]
	    {
		int playNextTimeout = (int)Math::round(sss_image_sec->getValue()) * (1000);
		Settings::getInstance()->setInt("ScreenSaverSwapImageTimeout", playNextTimeout);
		PowerSaver::updateTimeouts(); });

	// SHOW GAME NAME
	auto ss_controls = std::make_shared<SwitchComponent>(mWindow);
	ss_controls->setState(Settings::getInstance()->getBool("SlideshowScreenSaverGameName"));
	addWithLabel(_("SHOW GAME INFO"), ss_controls);
	addSaveFunc([ss_controls]
	    { Settings::getInstance()->setBool("SlideshowScreenSaverGameName", ss_controls->getState()); });

	// SHOW DATE TIME
	{
		bool showDateTime = Settings::getInstance()->getBool("ScreenSaverDateTime");

		auto datetime_screensaver = std::make_shared<SwitchComponent>(mWindow);
		datetime_screensaver->setState(showDateTime);
		addWithLabel(_("SHOW DATE TIME"), datetime_screensaver, selectItem == 6);

		datetime_screensaver->setOnChangedCallback([this, datetime_screensaver]()
		    {
				if (Settings::getInstance()->setBool("ScreenSaverDateTime", datetime_screensaver->getState()))
				{
					Window* pw = mWindow;
					delete this;
					pw->pushGui(new GuiGeneralScreensaverOptions(pw, 6));
				} });

		if (showDateTime)
		{
			auto sss_date_format = std::make_shared<OptionListComponent<std::string>>(mWindow, _("DATE FORMAT"), false);
			sss_date_format->addRange({ "%Y-%m-%d", "%d-%m-%Y", "%A, %B %d", "%b %d, %Y" }, Settings::getInstance()->getString("ScreenSaverDateFormat"));
			addWithLabel(_("DATE FORMAT"), sss_date_format);
			addSaveFunc([sss_date_format]
			    { Settings::getInstance()->setString("ScreenSaverDateFormat", sss_date_format->getSelected()); });

			auto sss_time_format = std::make_shared<OptionListComponent<std::string>>(mWindow, _("TIME FORMAT"), false);
			sss_time_format->addRange({ "%H:%M:%S", "%I:%M %p", "%p %I:%M" }, Settings::getInstance()->getString("ScreenSaverTimeFormat"));
			addWithLabel(_("TIME FORMAT"), sss_time_format);
			addSaveFunc([sss_time_format]
			    { Settings::getInstance()->setString("ScreenSaverTimeFormat", sss_time_format->getSelected()); });
		}
	}

	auto marquee_screensaver = std::make_shared<SwitchComponent>(mWindow);
	marquee_screensaver->setState(Settings::getInstance()->getBool("ScreenSaverMarquee"));
	addWithLabel(_("USE MARQUEE AS GAME INFO"), marquee_screensaver);
	addSaveFunc([marquee_screensaver]
	    { Settings::getInstance()->setBool("ScreenSaverMarquee", marquee_screensaver->getState()); });

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::DECORATIONS))
	{
		auto decoration_screensaver = std::make_shared<OptionListComponent<std::string>>(mWindow, _("DECORATION SET USED"), false);
		decoration_screensaver->addRange({ "none", "systems", "random" }, Settings::getInstance()->getString("ScreenSaverDecorations"));
		addWithLabel(_("DECORATION SET USED"), decoration_screensaver);
		addSaveFunc([decoration_screensaver]
		    { Settings::getInstance()->setString("ScreenSaverDecorations", decoration_screensaver->getSelected()); });
	}

	// stretch
	auto sss_stretch = std::make_shared<SwitchComponent>(mWindow);
	sss_stretch->setState(Settings::getInstance()->getBool("SlideshowScreenSaverStretch"));
	addWithLabel(_("STRETCH IMAGES"), sss_stretch);
	addSaveFunc([sss_stretch]
	    { Settings::getInstance()->setBool("SlideshowScreenSaverStretch", sss_stretch->getState()); });

	// Allow ScreenSaver Controls - ScreenSaverControls
	auto controls = std::make_shared<SwitchComponent>(mWindow);
	controls->setState(Settings::getInstance()->getBool("ScreenSaverControls"));
	addWithLabel(_("SCREENSAVER CONTROLS"), controls);
	addSaveFunc([controls]
	    { Settings::getInstance()->setBool("ScreenSaverControls", controls->getState()); });

	/*
	// background audio file
	auto sss_bg_audio_file = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, theme->Text.color);
	addEditableTextComponent(row, _("BACKGROUND AUDIO"), sss_bg_audio_file, Settings::getInstance()->getString("SlideshowScreenSaverBackgroundAudioFile"));
	addSaveFunc([sss_bg_audio_file] {
	Settings::getInstance()->setString("SlideshowScreenSaverBackgroundAudioFile", sss_bg_audio_file->getValue());
	});
	*/

	bool customSource = Settings::getInstance()->getBool("SlideshowScreenSaverCustomImageSource");

	// image source
	auto sss_custom_source = std::make_shared<SwitchComponent>(mWindow);
	sss_custom_source->setState(customSource);
	addWithLabel(_("USE CUSTOM IMAGES"), sss_custom_source, selectItem == 3);

	sss_custom_source->setOnChangedCallback([this, sss_custom_source]()
	    {
		if (Settings::getInstance()->setBool("SlideshowScreenSaverCustomImageSource", sss_custom_source->getState()))
		{
			Window* pw = mWindow;
			delete this;
			pw->pushGui(new GuiGeneralScreensaverOptions(pw, 3));
		} });

	if (customSource)
	{
		// custom image directory
		auto sss_image_dir = addBrowsablePath(_("CUSTOM IMAGE DIRECTORY"), Settings::getInstance()->getString("SlideshowScreenSaverImageDir"));
		addSaveFunc([sss_image_dir]
		    { Settings::getInstance()->setString("SlideshowScreenSaverImageDir", sss_image_dir->getValue()); });

		// recurse custom image directory
		auto sss_recurse = std::make_shared<SwitchComponent>(mWindow, Settings::getInstance()->getBool("SlideshowScreenSaverRecurse"));
		addWithLabel(_("USE IMAGES IN SUBFOLDERS OF CUSTOM DIRECTORY"), sss_recurse);
		addSaveFunc([sss_recurse]
		    { Settings::getInstance()->setBool("SlideshowScreenSaverRecurse", sss_recurse->getState()); });

		// custom image filter
		auto sss_image_filter = addEditableTextComponent(_("CUSTOM IMAGE FILE EXTENSIONS"), Settings::getInstance()->getString("SlideshowScreenSaverImageFilter"));
		addSaveFunc([sss_image_filter]
		    { Settings::getInstance()->setString("SlideshowScreenSaverImageFilter", sss_image_filter->getValue()); });
	}
}
