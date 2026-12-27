#include "guis/ChosenPads.h"

#include "InputConfig.h"
#include "InputManager.h"
#include "Settings.h"

#include <algorithm>
#include <string>

std::vector<InputConfig*> findChosenPads(const std::vector<InputConfig*>& pads)
{
	const auto setting = [](int player, const char* field)
	{ return Settings::getInstance()->getString("INPUT P" + std::to_string(player + 1) + field); };

	std::vector<InputConfig*> players(MAX_PLAYERS, nullptr);
	std::vector<InputConfig*> available = pads;
	for (int rule = 0; rule < 3; rule++)
	{
		for (int player = 0; player < MAX_PLAYERS; player++)
		{
			if (players[player] != nullptr)
				continue;

			const std::string path = setting(player, "PATH"), name = setting(player, "NAME"), guid = setting(player, "GUID");
			const auto it = std::find_if(available.begin(), available.end(), [&](InputConfig* pad)
			    {
				if (rule == 0)
					return !path.empty() && pad->getSortDevicePath() == path;
				return pad->getDeviceName() == name && (rule == 2 || pad->getDeviceGUIDString() == guid); });
			if (it == available.end())
				continue;

			players[player] = *it;
			available.erase(it);
		}
	}
	return players;
}
