#pragma once
#ifndef ES_APP_ONLINE_ONLINE_KEY_H
#define ES_APP_ONLINE_ONLINE_KEY_H

#include <string>

// The secret key of the player, kept in the settings (rust/es-utils/src/online.rs). Who has it is the player.
namespace OnlineKey
{
	// The one of this computer, made the first time
	std::string own();

	// Another one. With an empty one, the next call of own() makes a new key
	void change(const std::string& key);

	// What was typed, as it is kept, or nothing when it is not a key
	std::string clean(const std::string& typed);

	// The friend code of a key, or nothing when it is not a key
	std::string friendCode(const std::string& key);
}   // namespace OnlineKey

#endif   // ES_APP_ONLINE_ONLINE_KEY_H
