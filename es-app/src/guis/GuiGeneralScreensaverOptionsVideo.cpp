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

// The random video screensaver has its own page in the settings menu: the duration and the game
// info overlay, then the custom source switch and the folder, subfolder and extension filters that
// come with it.
void GuiGeneralScreensaverOptions::addVideoScreensaverOptions(int selectItem)
{
	mMenu.addGroup(_("RANDOM VIDEO SCREENSAVER SETTINGS"));

	const auto& theme = ThemeData::getMenuTheme();

	bool useCustomVideoSource = Settings::getInstance()->getBool("SlideshowScreenSaverCustomVideoSource");

	// timeout to swap videos
	auto swap = std::make_shared<SliderComponent>(mWindow, 10.f, 1000.f, 1.f, "s");
	swap->setValue((float)(Settings::getInstance()->getInt("ScreenSaverSwapVideoTimeout") / (1000)));
	addWithLabel(_("VIDEO DURATION (SECS)"), swap);
	addSaveFunc([swap]
	    {
		int playNextTimeout = (int)Math::round(swap->getValue()) * (1000);
		Settings::getInstance()->setInt("ScreenSaverSwapVideoTimeout", playNextTimeout);
		PowerSaver::updateTimeouts(); });

	// Render Video Game Name as subtitles
	auto ss_info = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SHOW GAME INFO"), false);
	ss_info->addRange({ "always", "start & end", "never" }, Settings::getInstance()->getString("ScreenSaverGameInfo"));

	std::vector<std::string> info_type = { "always", "start & end", "never" };
	for (auto it = info_type.cbegin(); it != info_type.cend(); it++)
		ss_info->add(_(it->c_str()), *it, Settings::getInstance()->getString("ScreenSaverGameInfo") == *it);

	addWithLabel(_("SHOW GAME INFO"), ss_info);
	addSaveFunc([ss_info]
	    { Settings::getInstance()->setString("ScreenSaverGameInfo", ss_info->getSelected()); });

	// SHOW DATE TIME
	{
		bool showDateTime = Settings::getInstance()->getBool("ScreenSaverDateTime");

		auto datetime_screensaver = std::make_shared<SwitchComponent>(mWindow);
		datetime_screensaver->setState(showDateTime);
		addWithLabel(_("SHOW DATE TIME"), datetime_screensaver, selectItem == 5);

		datetime_screensaver->setOnChangedCallback([this, datetime_screensaver]()
		    {
				if (Settings::getInstance()->setBool("ScreenSaverDateTime", datetime_screensaver->getState()))
				{
					Window* pw = mWindow;
					delete this;
					pw->pushGui(new GuiGeneralScreensaverOptions(pw, 5));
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

	bool advancedOptions = true;

	if (advancedOptions && !useCustomVideoSource)
	{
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
	}

	auto stretch_screensaver = std::make_shared<SwitchComponent>(mWindow);
	stretch_screensaver->setState(Settings::getInstance()->getBool("StretchVideoOnScreenSaver"));
	addWithLabel(_("STRETCH VIDEOS"), stretch_screensaver);
	addSaveFunc([stretch_screensaver]
	    { Settings::getInstance()->setBool("StretchVideoOnScreenSaver", stretch_screensaver->getState()); });

	auto ss_video_mute = std::make_shared<SwitchComponent>(mWindow);
	ss_video_mute->setState(Settings::getInstance()->getBool("ScreenSaverVideoMute"));
	addWithLabel(_("MUTE VIDEO AUDIO"), ss_video_mute);
	addSaveFunc([ss_video_mute]
	    { Settings::getInstance()->setBool("ScreenSaverVideoMute", ss_video_mute->getState()); });

	// Allow ScreenSaver Controls - ScreenSaverControls
	auto controls = std::make_shared<SwitchComponent>(mWindow);
	controls->setState(Settings::getInstance()->getBool("ScreenSaverControls"));
	addWithLabel(_("SCREENSAVER CONTROLS"), controls);
	addSaveFunc([controls]
	    { Settings::getInstance()->setBool("ScreenSaverControls", controls->getState()); });

	// video source
	auto sss_custom_source = std::make_shared<SwitchComponent>(mWindow);
	sss_custom_source->setState(useCustomVideoSource);
	addWithLabel(_("USE CUSTOM VIDEOS"), sss_custom_source, selectItem == 2);
	sss_custom_source->setOnChangedCallback([this, sss_custom_source]()
	    {
		if (Settings::getInstance()->setBool("SlideshowScreenSaverCustomVideoSource", sss_custom_source->getState()))
		{
			Window* pw = mWindow;
			delete this;
			pw->pushGui(new GuiGeneralScreensaverOptions(pw, 2));
		} });

	if (useCustomVideoSource)
	{
		// custom video directory
		auto sss_image_dir = addBrowsablePath(_("CUSTOM VIDEO DIRECTORY"), Settings::getInstance()->getString("SlideshowScreenSaverVideoDir"));
		addSaveFunc([sss_image_dir]
		    { Settings::getInstance()->setString("SlideshowScreenSaverVideoDir", sss_image_dir->getValue()); });

		// recurse custom video directory
		auto sss_recurse = std::make_shared<SwitchComponent>(mWindow, Settings::getInstance()->getBool("SlideshowScreenSaverVideoRecurse"));
		addWithLabel(_("USE VIDEOS IN SUBFOLDERS OF CUSTOM DIRECTORY"), sss_recurse);
		addSaveFunc([sss_recurse]
		    { Settings::getInstance()->setBool("SlideshowScreenSaverVideoRecurse", sss_recurse->getState()); });

		// custom video filter
		auto sss_image_filter = addEditableTextComponent(_("CUSTOM VIDEO FILE EXTENSIONS"), Settings::getInstance()->getString("SlideshowScreenSaverVideoFilter"));
		addSaveFunc([sss_image_filter]
		    { Settings::getInstance()->setString("SlideshowScreenSaverVideoFilter", sss_image_filter->getValue()); });
	}
}
