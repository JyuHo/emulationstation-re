#include "guis/GuiMenuInternal.h"

// Audio output device and profile selection.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addSystemAudioOptions(GuiSettings* s)
{
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::AUDIODEVICE))
	{
		{
			// audio device
			auto optionsAudio = std::make_shared<OptionListComponent<std::string>>(mWindow, _("AUDIO OUTPUT"), false);

			std::string selectedAudio = SystemConf::getInstance()->get("audio.device");
			if (selectedAudio.empty())
				selectedAudio = "auto";

			auto fillAudio = [selectedAudio](OptionListComponent<std::string>* list, const std::vector<std::string>& availableAudio)
			{
				bool afound = false;
				for (auto it = availableAudio.begin(); it != availableAudio.end(); it++)
				{
					std::vector<std::string> tokens = Utils::String::split(*it, '\t');

					if (selectedAudio == tokens.at(0))
						afound = true;

					if (tokens.size() >= 2)
					{
						// concatenat the ending words
						std::string vname = "";
						for (unsigned int i = 1; i < tokens.size(); i++)
						{
							if (i > 2)
								vname += ' ';
							vname += tokens.at(i);
						}
						list->add(vname, tokens.at(0), selectedAudio == tokens.at(0));
					}
					else
						list->add((*it), (*it), selectedAudio == tokens.at(0));
				}

				if (!afound)
					list->add(selectedAudio, selectedAudio, true);
			};

			fillAudio(optionsAudio.get(), {});
			optionsAudio->populateAsync<std::vector<std::string>>([]
			    { return ApiSystem::getInstance()->getAvailableAudioOutputDevices(); }, fillAudio);

			s->addWithLabel(_("AUDIO OUTPUT"), optionsAudio);

			s->addSaveFunc([optionsAudio, selectedAudio]
			    {
				if (optionsAudio->changed())
				{
					SystemConf::getInstance()->set("audio.device", optionsAudio->getSelected());
					ApiSystem::getInstance()->setAudioOutputDevice(optionsAudio->getSelected());
				}
				SystemConf::getInstance()->saveSystemConf(); });
		}

		// audio profile
		{
			auto optionsAudioProfile = std::make_shared<OptionListComponent<std::string>>(mWindow, _("AUDIO PROFILE"), false);

			std::string selectedAudioProfile = SystemConf::getInstance()->get("audio.profile");
			if (selectedAudioProfile.empty())
				selectedAudioProfile = "auto";

			auto fillAudioProfiles = [selectedAudioProfile](OptionListComponent<std::string>* list, const std::vector<std::string>& availableAudioProfiles)
			{
				bool afound = false;
				for (auto it = availableAudioProfiles.begin(); it != availableAudioProfiles.end(); it++)
				{
					std::vector<std::string> tokens = Utils::String::split(*it, '\t');

					if (selectedAudioProfile == tokens.at(0))
						afound = true;

					std::string vname = "";
					if (tokens.size() >= 2)
					{
						// Check if the profile contains "bluez_card" and remove it from the display name
						if (tokens.at(1).find("bluez_card") != std::string::npos)
						{
							// Skip the "bluez_card" token and use the remaining tokens for the display name
							for (unsigned int i = 2; i < tokens.size(); i++)
							{
								if (i > 2)
									vname += ' ';
								vname += tokens.at(i);
							}
						}
						else
						{
							// Normal concatenation for other profiles
							for (unsigned int i = 1; i < tokens.size(); i++)
							{
								if (i > 1)
									vname += ' ';
								vname += tokens.at(i);
							}
						}
						list->add(vname, tokens.at(0), selectedAudioProfile == tokens.at(0));
					}
					else
						list->add((*it), (*it), selectedAudioProfile == tokens.at(0));
				}

				if (afound == false)
					list->add(selectedAudioProfile, selectedAudioProfile, true);
			};

			fillAudioProfiles(optionsAudioProfile.get(), {});
			optionsAudioProfile->populateAsync<std::vector<std::string>>([]
			    { return ApiSystem::getInstance()->getAvailableAudioOutputProfiles(); }, fillAudioProfiles);

			s->addWithDescription(_("AUDIO PROFILE"), _("Available options can change depending on current audio output."), optionsAudioProfile);

			s->addSaveFunc([optionsAudioProfile, selectedAudioProfile]
			    {
				if (optionsAudioProfile->changed()) {
					SystemConf::getInstance()->set("audio.profile", optionsAudioProfile->getSelected());
					ApiSystem::getInstance()->setAudioOutputProfile(optionsAudioProfile->getSelected());
				}
				SystemConf::getInstance()->saveSystemConf(); });
		}
	}
}
