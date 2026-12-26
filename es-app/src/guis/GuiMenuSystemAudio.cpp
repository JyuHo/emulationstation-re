#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

// Audio output device and profile selection.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

static void fillSoundList(OptionListComponent<std::string>* list, const std::vector<std::string>& available, const std::string& selected)
{
	bool found = false;
	for (const auto& line : available)
	{
		const std::string id = Utils::RustText::text(es_sound_id(Utils::RustText::view(line)));
		std::string name;
		es_sound_name(Utils::RustText::view(line), &name, Utils::RustText::append);
		list->add(name, id, selected == id);
		found = found || selected == id;
	}

	if (!found)
		list->add(selected, selected, true);
}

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
			{ fillSoundList(list, availableAudio, selectedAudio); };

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
			{ fillSoundList(list, availableAudioProfiles, selectedAudioProfile); };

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
