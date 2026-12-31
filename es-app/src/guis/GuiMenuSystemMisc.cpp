#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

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
			std::vector<EsText> timezones;
			for (const auto& tz : availableTimezones)
				timezones.push_back(Utils::RustText::view(tz));
			const std::string currentTZ = Utils::RustText::text(es_timezone_selected(Utils::RustText::view(ApiSystem::getInstance()->getCurrentTimezone()), { timezones.data(), timezones.size() }));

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
}

void GuiMenuPages::addSystemPowerOptions(GuiSettings* s)
{
	// power saver
	auto power_saver = std::make_shared<OptionListComponent<std::string>>(mWindow, _("POWER SAVING MODE"), false);
	es_power_saver_choices(Utils::RustText::view(Settings::PowerSaverMode()), power_saver.get(), [](void* out, EsRowLabel label, EsText value, bool isChosen)
	    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(label), Utils::RustText::text(value), isChosen); });
	s->addWithDescription(_("POWER SAVING MODE"), _("Reduces power consumption when idle (useful for handhelds)."), power_saver);
	s->addSaveFunc([power_saver]
	    {
		if (es_power_saver_turns_sounds_off(Utils::RustText::view(Settings::PowerSaverMode()), Utils::RustText::view(power_saver->getSelected())))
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
			std::string setting;
			es_brightness_setting(n, &setting, Utils::RustText::append);
			brightnessComponent->setValue(brightness.value);
			brightnessComponent->setOnValueChanged([brightness, setting](const float& newVal)
			    {
	      BrightnessDevice brightness_new = brightness;
	      brightness_new.value = (int)Math::round(newVal);

	      ApiSystem::getInstance()->setBrightness(brightness_new);
	      SystemConf::getInstance()->set(setting, std::to_string((int)Math::round(newVal))); });

			std::string lnstr;
			es_brightness_suffix(n, &lnstr, Utils::RustText::append);
			s->addWithLabel(_("BRIGHTNESS") + lnstr, brightnessComponent);
		}
	}
}
