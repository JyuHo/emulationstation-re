#pragma once
#ifndef ES_APP_ONLINE_ONLINE_NEXT_KEY_H
#define ES_APP_ONLINE_ONLINE_NEXT_KEY_H

#include <string>

// The key that will replace the one of the player, when it was stolen
namespace OnlineNextKey
{
	// Always the same for a key, until it is used: if the answer of the server is lost, the player asks again with it
	std::string of(const std::string& key);

	// The player has it now
	void use(const std::string& next);
}   // namespace OnlineNextKey

#endif   // ES_APP_ONLINE_ONLINE_NEXT_KEY_H
