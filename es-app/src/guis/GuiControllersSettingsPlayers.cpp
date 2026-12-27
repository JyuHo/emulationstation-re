#include "GuiControllersSettings.h"
#include "GuiControllersSettingsInternal.h"
#include "guis/ChosenPads.h"

#include "InputManager.h"
#include "Log.h"
#include "Settings.h"
#include "components/OptionListComponent.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

std::vector<GuiControllersSettings::PlayerOption> GuiControllersSettings::setupPlayerAssignments()
{
	addGroup(controllers_group_label);

	// clear the current loaded inputs
	clearLoadedInput();

	std::vector<PlayerOption> options;
	const auto configList = InputManager::getInstance()->getInputConfigs();
	const auto chosenPads = findChosenPads(configList);

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		std::string confName = Utils::String::format("INPUT P%iNAME", player + 1);
		std::string confGuid = Utils::String::format("INPUT P%iGUID", player + 1);
		std::string confPath = Utils::String::format("INPUT P%iPATH", player + 1);

		std::string label = Utils::String::format(gettext_playerid.c_str(), player + 1);

		auto inputOptionList = std::make_shared<OptionListComponent<InputConfigInfo*>>(mWindow, label, false);
		inputOptionList->add(_("default"), nullptr, false);
		options.push_back(inputOptionList);

		// Checking if a setting has been saved, else setting to default
		std::string configuratedName = Settings::getInstance()->getString(confName);
		std::string configuratedGuid = Settings::getInstance()->getString(confGuid);
		std::string configuratedPath = Settings::getInstance()->getString(confPath);

		// For each available and configured input
		for (const auto& config : configList)
		{
			std::string displayName = "#" + std::to_string(config->getDeviceIndex()) + " " + config->getDeviceName();
			InputConfigInfo* newInputConfig = new InputConfigInfo(config->getDeviceName(), config->getDeviceGUIDString(), config->getSortDevicePath());
			mLoadedInput.push_back(newInputConfig);

			if (config == chosenPads[player])
			{
				LOG(LogWarning) << "adding entry for player" << player << " (selected): " << config->getDeviceName() << "  " << config->getDeviceGUIDString() << "  " << config->getDevicePath();
				inputOptionList->add(displayName, newInputConfig, true);
			}
			else
			{
				LOG(LogInfo) << "adding entry for player" << player << " (not selected): " << config->getDeviceName() << "  " << config->getDeviceGUIDString() << "  " << config->getDevicePath();
				inputOptionList->add(displayName, newInputConfig, false);
			}
		}

		// It stays the one of the player until another is chosen
		if (chosenPads[player] == nullptr && !configuratedName.empty() && configuratedName != "DEFAULT")
		{
			mLoadedInput.push_back(new InputConfigInfo(configuratedName, configuratedGuid, configuratedPath));
			inputOptionList->add(configuratedName + " (" + _("NOT CONNECTED") + ")", mLoadedInput.back(), true);
		}

		if (!inputOptionList->hasSelection())
			inputOptionList->selectFirstItem();

		// Populate controllers list
		addWithLabel(label, inputOptionList);
	}

	return options;
}

void GuiControllersSettings::setupPlayerSave(const std::vector<PlayerOption>& options)
{
	addSaveFunc([options]
	    {
		bool changed = false;

		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			std::string confName = Utils::String::format("INPUT P%iNAME", player + 1);
			std::string confGuid = Utils::String::format("INPUT P%iGUID", player + 1);
			std::string confPath = Utils::String::format("INPUT P%iPATH", player + 1);

			const auto& input = options.at(player);

			InputConfigInfo* selected = input->getSelected();
			if (selected == nullptr)
			{
				changed |= Settings::getInstance()->setString(confName, "DEFAULT");
				changed |= Settings::getInstance()->setString(confGuid, "");
				changed |= Settings::getInstance()->setString(confPath, "");
			}
			else if (input->changed())
			{
				LOG(LogInfo) << "Found the selected controller : " << input->getSelectedName() << ", " << selected->guid << ", " << selected->path;

				changed |= Settings::getInstance()->setString(confName, selected->name);
				changed |= Settings::getInstance()->setString(confGuid, selected->guid);
				changed |= Settings::getInstance()->setString(confPath, selected->path);
			}
		}

		if (changed)
			Settings::getInstance()->saveFile();

		// this is dependant of this configuration, thus update it
		InputManager::getInstance()->computeLastKnownPlayersDeviceIndexes(); });
}
