// The pad of each player, in the page of the controllers.
#include "guis/GuiControllersSettings.h"

#include "InputManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "components/OptionListComponent.h"
#include "es_rust.h"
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
		return "INPUT P" + std::to_string(player + 1) + field;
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

	const Pad NO_PAD = { "", "DEFAULT", "" };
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
		labels.push_back("#" + std::to_string(config->getDeviceIndex()) + " " + config->getDeviceName());
	}
	const auto places = placesOf(pads);

	addGroup(_("PLAYER ASSIGNMENTS"));
	std::vector<std::shared_ptr<OptionListComponent<int>>> lists;
	for (int player = 0; player < MAX_PLAYERS; ++player)
	{
		const std::string label = Utils::String::format(_("P%i'S CONTROLLER").c_str(), player + 1);
		const std::string chosen = chosenPad(player).name;
		const bool isMissing = places[player] < 0 && !chosen.empty() && chosen != NO_PAD.name;

		auto list = std::make_shared<OptionListComponent<int>>(mWindow, label, false);
		list->add(_("default"), IS_DEFAULT, places[player] < 0 && !isMissing);
		for (int place = 0; place < static_cast<int>(pads.size()); ++place)
			list->add(labels[place], place + 1, place == places[player]);
		if (isMissing)   // it stays the one of the player until another is chosen
			list->add(chosen + " (" + _("NOT CONNECTED") + ")", IS_MISSING, true);
		addWithLabel(label, list);
		lists.push_back(list);
	}

	addSaveFunc([pads, lists]
	    {
		for (int player = 0; player < MAX_PLAYERS; ++player)
			if (lists[player]->changed() && lists[player]->getSelected() != IS_MISSING)
				choosePad(player, lists[player]->getSelected() == IS_DEFAULT ? NO_PAD : pads[lists[player]->getSelected() - 1]);
		InputManager::getInstance()->computeLastKnownPlayersDeviceIndexes(); });
}
