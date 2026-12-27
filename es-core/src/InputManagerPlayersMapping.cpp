#include "InputManager.h"

#include "InputConfig.h"
#include "InputManagerInternal.h"
#include "Log.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <array>
#include <mutex>
#include <string>
#include <vector>

// Gives a pad to each player. The one that the user chose comes first: the one plugged in at the same place
// (PATH), or else one of the same model (GUID and NAME), or else one of the same name. The players without a
// choice, or whose pad is not plugged in, get the pads that are left, in the order of their places. Without
// enough pads for all of them, the last players leave theirs to the first ones, so that there is always a
// player 1. The rules are in es-utils/src/inputs.rs.
std::map<int, InputConfig*> InputManager::computePlayersConfigs()
{
	std::unique_lock<std::mutex> lock(mJoysticksLock);

	std::vector<InputConfig*> configs;
	std::vector<std::string> paths;
	for (const auto& [id, config] : mInputConfigs)
	{
		if (config != nullptr && config->isConfigured())
		{
			configs.push_back(config);
			paths.push_back(config->getSortDevicePath());
		}
	}

	using Utils::RustText::view;

	std::vector<EsPlayerPad> pads;
	for (size_t i = 0; i < configs.size(); i++)
		pads.push_back({ view(paths[i]), view(configs[i]->getDeviceName()), view(configs[i]->getDeviceGUIDString()), configs[i]->getDeviceIndex() });

	// The texts must outlive the call, which only borrows them
	std::array<std::array<std::string, 3>, MAX_PLAYERS> texts;
	std::array<EsPlayerPad, MAX_PLAYERS> choices;
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		const std::string prefix = "INPUT P" + std::to_string(player + 1);
		texts[player] = { Settings::getInstance()->getString(prefix + "PATH"), Settings::getInstance()->getString(prefix + "NAME"), Settings::getInstance()->getString(prefix + "GUID") };
		choices[player] = { view(texts[player][0]), view(texts[player][1]), view(texts[player][2]), 0 };
	}

	std::array<int32_t, MAX_PLAYERS> players;
	es_inputs_assign({ pads.data(), pads.size() }, { choices.data(), choices.size() }, players.data());

	std::map<int, InputConfig*> playerJoysticks;
	for (int player = 0; player < MAX_PLAYERS; player++)
		if (players[player] >= 0)
			playerJoysticks[player] = configs[players[player]];

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		auto it = playerJoysticks.find(player);
		if (it == playerJoysticks.cend() || it->second == nullptr)
			continue;

		LOG(LogInfo) << "computePlayersConfigs : Player " << player << " => " << it->second->getDevicePath();
	}

	return playerJoysticks;
}
