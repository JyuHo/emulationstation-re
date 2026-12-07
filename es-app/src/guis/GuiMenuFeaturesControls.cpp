#include "guis/GuiMenuInternal.h"

// Custom feature rows for text, files, switches and sliders.
//
// The preset name decides which control is built and how its value is stored. Switch presets
// differ in their default and in the value written when the switch is off, so each branch keeps
// the exact encoding used by the feature definition files. Sliders parse their range from the
// preset parameters and save the numeric value as text, while text and file presets delegate to
// the GuiSettings helpers. Descriptions are translated with the game_options context so feature
// authors can provide their own strings.

void GuiMenuPages::addFeatureTextField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName)
{
	GuiSettings* settings = context.settings;

	if (feat.preset == "input")
	{
		settings->addInputTextConfigRow(pgettext("game_options", feat.name.c_str()), storageName, false);
		return;
	}

	if (feat.preset == "password")
	{
		settings->addInputTextConfigRow(pgettext("game_options", feat.name.c_str()), storageName, true);
		return;
	}

	if (feat.preset == "image")
	{
		settings->addFileBrowser(pgettext("game_options", feat.name.c_str()), storageName, GuiFileBrowser::IMAGES);
		return;
	}

	if (feat.preset == "video")
	{
		settings->addFileBrowser(pgettext("game_options", feat.name.c_str()), storageName, GuiFileBrowser::VIDEO);
		return;
	}

	if (feat.preset == "folder")
	{
		settings->addFileBrowser(pgettext("game_options", feat.name.c_str()), storageName, GuiFileBrowser::DIRECTORY);
		return;
	}

	if (feat.preset == "document")
	{
		settings->addFileBrowser(pgettext("game_options", feat.name.c_str()), storageName, GuiFileBrowser::MANUALS);
		return;
	}

	if (feat.preset == "files")
	{
		settings->addFileBrowser(pgettext("game_options", feat.name.c_str()), storageName, GuiFileBrowser::FILES);
		return;
	}
}

void GuiMenuPages::addFeatureSwitchField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue)
{
	Window* window = context.window;
	GuiSettings* settings = context.settings;

	if (feat.preset == "switch" || feat.preset == "switch_default_off")
	{
		auto switchComponent = std::make_shared<SwitchComponent>(window);
		switchComponent->setState(storedValue == "1");

		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), switchComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), switchComponent);

		settings->addSaveFunc([storageName, switchComponent]
		    { SystemConf::getInstance()->set(storageName, switchComponent->getState() ? "1" : ""); });
		return;
	}

	if (feat.preset == "switchauto")
	{
		auto switchComponent = std::make_shared<SwitchComponent>(window);
		switchComponent->setHasAuto(true);
		switchComponent->setAutoState(storedValue == "");
		switchComponent->setState(storedValue == "1");

		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), switchComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), switchComponent);

		settings->addSaveFunc([storageName, switchComponent]
		    { SystemConf::getInstance()->set(storageName, switchComponent->getAutoState() ? "" : (switchComponent->getState() ? "1" : "0")); });
		return;
	}

	if (feat.preset == "switchon" || feat.preset == "switch_default_on")
	{
		auto switchComponent = std::make_shared<SwitchComponent>(window);
		switchComponent->setState(storedValue != "0");

		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), switchComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), switchComponent);

		settings->addSaveFunc([storageName, switchComponent]
		    { SystemConf::getInstance()->set(storageName, switchComponent->getState() ? "" : "0"); });
		return;
	}

	if (feat.preset == "switchoff" || feat.preset == "switch_default_off_reverse_value")
	{
		auto switchComponent = std::make_shared<SwitchComponent>(window);
		switchComponent->setState(storedValue != "1");

		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), switchComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), switchComponent);

		settings->addSaveFunc([storageName, switchComponent]
		    { SystemConf::getInstance()->set(storageName, switchComponent->getState() ? "" : "1"); });
		return;
	}
}

void GuiMenuPages::addFeatureSliderField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue)
{
	Window* window = context.window;
	GuiSettings* settings = context.settings;

	if (feat.preset == "slider")
	{
		std::vector<std::string> tokens = Utils::String::split(feat.preset_parameters, ' ');

		float slider_from = 0.0f;
		float slider_to = 100.0f;
		float slider_step = 1.0f;
		float slider_default = 0.0f;
		std::string slider_suffix = "";

		if (tokens.size() >= 1)
			slider_from = Utils::String::toFloat(tokens.at(0));
		if (tokens.size() >= 2)
			slider_to = Utils::String::toFloat(tokens.at(1));
		if (tokens.size() >= 3)
			slider_step = Utils::String::toFloat(tokens.at(2));
		if (tokens.size() >= 4)
			slider_default = Utils::String::toFloat(tokens.at(3));
		if (tokens.size() >= 5)
			slider_suffix = tokens.at(4);

		auto sliderComponent = std::make_shared<SliderComponent>(window, slider_from, slider_to, slider_step, slider_suffix);
		if (storedValue == "")
		{
			sliderComponent->setValue(slider_default);
		}
		else
		{
			sliderComponent->setValue(Utils::String::toFloat(storedValue));
		}

		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), sliderComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), sliderComponent);

		settings->addSaveFunc([storageName, sliderComponent]
		    { SystemConf::getInstance()->set(storageName, std::to_string(sliderComponent->getValue())); });
		return;
	}

	if (feat.preset == "sliderauto")
	{
		std::vector<std::string> tokens = Utils::String::split(feat.preset_parameters, ' ');
		float slider_from = 0.0f;
		float slider_to = 100.0f;
		float slider_step = 1.0f;
		std::string slider_suffix = "";

		// Parse parameters from the preset
		if (tokens.size() >= 1)
			slider_from = Utils::String::toFloat(tokens.at(0));
		if (tokens.size() >= 2)
			slider_to = Utils::String::toFloat(tokens.at(1));
		if (tokens.size() >= 3)
			slider_step = Utils::String::toFloat(tokens.at(2));
		if (tokens.size() >= 4)
			slider_suffix = tokens.at(3);

		auto sliderComponent = std::make_shared<SliderComponent>(window, slider_from, slider_to, slider_step, slider_suffix, true);

		if (storedValue.empty())
		{
			// Set to AUTO if no saved value exists
			sliderComponent->setAuto(true);
		}
		else
		{
			// Set to the stored value
			sliderComponent->setValue(Utils::String::toFloat(storedValue));
		}

		// Add the slider to the settings menu
		if (!feat.description.empty())
			settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), sliderComponent);
		else
			settings->addWithLabel(pgettext("game_options", feat.name.c_str()), sliderComponent);

		// Save the slider value
		settings->addSaveFunc([storageName, sliderComponent]
		    {
			float value = sliderComponent->getValue();

			// If the value is AUTO, save an empty string
			if (sliderComponent->getAuto())
			{
				SystemConf::getInstance()->set(storageName, "");
			}
			else
			{
				// Save the actual slider value
				SystemConf::getInstance()->set(storageName, std::to_string(value));
			} });

		return;
	}
}
