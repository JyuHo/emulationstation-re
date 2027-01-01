// The pad of each player, in the page of the controllers.
#include "guis/GuiControllersSettings.h"

#include "InputManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "components/OptionListComponent.h"
#include "es_rust.h"
#include "es_rust_ui_more.h"
#include "es_rust_ui_texts.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <array>
#include <vector>

namespace
{
	struct Pad
	{
		std::string path, name, guid;

		EsPlayerPad view() const
		{
			return { Utils::RustText::view(path), Utils::RustText::view(name), Utils::RustText::view(guid), 0 };
		}
	};

	std::string settingOf(int player, const char* field)
	{
		std::string key;
		es_controller_pad_setting_key(player, Utils::RustText::view(std::string_view(field)), &key, Utils::RustText::append);
		return key;
	}

	Pad chosenPad(int player)
	{
		auto* settings = Settings::getInstance();
		return { settings->getString(settingOf(player, "PATH")), settings->getString(settingOf(player, "NAME")), settings->getString(settingOf(player, "GUID")) };
	}

	void choosePad(int player, const Pad& pad)
	{
		auto* settings = Settings::getInstance();
		settings->setString(settingOf(player, "PATH"), pad.path);
		settings->setString(settingOf(player, "NAME"), pad.name);
		settings->setString(settingOf(player, "GUID"), pad.guid);
	}

	Pad noPad()
	{
		return { "", Utils::RustText::text(es_controller_default_pad_name()), "" };
	}

	constexpr int IS_DEFAULT = 0, IS_MISSING = -1;   // or the place of the pad, from 1

	// The place of the pad that each player chose, or -1: the same as the ones a game gets
	std::array<int32_t, MAX_PLAYERS> placesOf(const std::vector<Pad>& pads)
	{
		std::array<Pad, MAX_PLAYERS> chosen;
		std::array<EsPlayerPad, MAX_PLAYERS> choices;
		for (int player = 0; player < MAX_PLAYERS; ++player)
		{
			chosen[player] = chosenPad(player);
			choices[player] = chosen[player].view();
		}
		std::vector<EsPlayerPad> plugged;
		for (const Pad& pad : pads)
			plugged.push_back(pad.view());

		std::array<int32_t, MAX_PLAYERS> places;
		es_inputs_chosen({ plugged.data(), plugged.size() }, { choices.data(), choices.size() }, places.data());
		return places;
	}
}   // namespace

void GuiControllersSettings::addPlayers()
{
	std::vector<Pad> pads;
	std::vector<std::string> labels;
	for (InputConfig* config : InputManager::getInstance()->getInputConfigs())
	{
		pads.push_back({ config->getSortDevicePath(), config->getDeviceName(), config->getDeviceGUIDString() });
		std::string label;
		es_controller_pad_label(config->getDeviceIndex(), Utils::RustText::view(config->getDeviceName()), &label, Utils::RustText::append);
		labels.push_back(label);
	}
	const auto places = placesOf(pads);

	addGroup(_("PLAYER ASSIGNMENTS"));
	std::vector<std::shared_ptr<OptionListComponent<int>>> lists;
	for (int player = 0; player < MAX_PLAYERS; ++player)
	{
		std::string label;
		es_controller_player_title(player, &UiTexts::host(), &label, Utils::RustText::append);
		const std::string chosen = chosenPad(player).name;
		const bool isMissing = es_controller_player_missing(places[player], Utils::RustText::view(chosen));

		auto list = std::make_shared<OptionListComponent<int>>(mWindow, label, false);
		list->add(_("default"), IS_DEFAULT, es_controller_player_default_selected(places[player], isMissing));
		for (int place = 0; place < static_cast<int>(pads.size()); ++place)
		{
			const bool selected = es_controller_player_pad_selected(places[player], place);
			list->add(labels[place], place + 1, selected);
		}
		if (isMissing)   // it stays the one of the player until another is chosen
		{
			std::string missing;
			es_controller_missing_label(Utils::RustText::view(chosen), &UiTexts::host(), &missing, Utils::RustText::append);
			list->add(missing, IS_MISSING, true);
		}
		addWithLabel(label, list);
		lists.push_back(list);
	}

	addSaveFunc([pads, lists]
	    {
		for (int player = 0; player < MAX_PLAYERS; ++player)
		{
			const EsControllerPadSave choice = es_controller_pad_save(lists[player]->changed(), lists[player]->getSelected(), pads.size());
			if (choice.kind == EsControllerPadSaveKind::Unchanged)
				continue;
			choosePad(player, choice.kind == EsControllerPadSaveKind::Default ? noPad() : pads[choice.pad]);
		}
		InputManager::getInstance()->computeLastKnownPlayersDeviceIndexes(); });
}
