#include "guis/GuiMenuInternal.h"

// Timezone, power saving, text to speech and brightness.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addSystemTimezoneOptions(GuiSettings* s)
{
	// Timezone
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::TIMEZONES))
	{
		VectorEx<std::string> availableTimezones = ApiSystem::getInstance()->getTimezones();
		if (availableTimezones.size() > 0)
		{
			std::string currentTZ = ApiSystem::getInstance()->getCurrentTimezone();
			if (currentTZ.empty() || !availableTimezones.any([currentTZ](const std::string& tz)
			                             { return tz == currentTZ; }))
				currentTZ = "Europe/Paris";

			auto tzChoices = std::make_shared<OptionListComponent<std::string>>(mWindow, _("SELECT YOUR TIME ZONE"), false);

			for (const auto& tz : availableTimezones)
				tzChoices->add(_(Utils::String::toUpper(tz).c_str()), tz, currentTZ == tz);

			s->addWithLabel(_("TIME ZONE"), tzChoices);
			s->addSaveFunc([tzChoices]
			    {
				if (SystemConf::getInstance()->set("system.timezone", tzChoices->getSelected()))
					ApiSystem::getInstance()->setTimezone(tzChoices->getSelected()); });
		}
	}

	// Clock time format (14:42 or 2:42 pm)
	s->addSwitch(_("SHOW CLOCK IN 12-HOUR FORMAT"), "ClockMode12", true);
}

void GuiMenuPages::addSystemPowerOptions(GuiSettings* s)
{
	// power saver
	auto power_saver = std::make_shared<OptionListComponent<std::string>>(mWindow, _("POWER SAVING MODE"), false);
	power_saver->addRange({
	                          { _("DISABLED"), "disabled" },
	                          { _("DEFAULT"), "default" },
	                          { _("ENHANCED"), "enhanced" },
	                          { _("INSTANT"), "instant" },
	                      },
	    Settings::PowerSaverMode());
	s->addWithDescription(_("POWER SAVING MODE"), _("Reduces power consumption when idle (useful for handhelds)."), power_saver);
	s->addSaveFunc([power_saver]
	    {
		if (Settings::PowerSaverMode() != "instant" && power_saver->getSelected() == "instant")
			Settings::getInstance()->setBool("EnableSounds", false);

		Settings::setPowerSaverMode(power_saver->getSelected());
		PowerSaver::init(); });

#if defined(_ENABLE_TTS_)
	if (TextToSpeech::getInstance()->isAvailable())
	{
		// tts
		auto tts = std::make_shared<SwitchComponent>(mWindow);
		tts->setState(Settings::getInstance()->getBool("TTS"));
		s->addWithLabel(_("SCREEN READER (TEXT TO SPEECH)"), tts);
		s->addSaveFunc([tts]
		    {
			 if(TextToSpeech::getInstance()->isEnabled() != tts->getState()) {
			   TextToSpeech::getInstance()->enable(tts->getState());
			   Settings::getInstance()->setBool("TTS", tts->getState());
			 } });
	}
#endif
}

void GuiMenuPages::addSystemBrightnessOptions(GuiSettings* s)
{
	// brightness
	std::vector<BrightnessDevice> brightnesses;
	if (ApiSystem::getInstance()->getBrightness(brightnesses))
	{
		int n = 0;
		for (const auto& brightness : brightnesses)
		{
			n++;
			auto brightnessComponent = std::make_shared<SliderComponent>(mWindow, 1.f, 100.f, 1.f, "%");
			brightnessComponent->setValue(brightness.value);
			brightnessComponent->setOnValueChanged([n, brightness](const float& newVal)
			    {
	      BrightnessDevice brightness_new = brightness;
	      brightness_new.value = (int)Math::round(newVal);

	      ApiSystem::getInstance()->setBrightness(brightness_new);
	      std::string nstr = "";
	      if(n > 1) {
		nstr = std::to_string(n);
	      }
	      SystemConf::getInstance()->set("display.brightness"+nstr, std::to_string((int)Math::round(newVal))); });

			std::string lnstr = "";
			if (n > 1)
			{
				lnstr = " " + std::to_string(n);
			}
			s->addWithLabel(_("BRIGHTNESS") + lnstr, brightnessComponent);
		}
	}
}
