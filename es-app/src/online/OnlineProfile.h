#pragma once
#ifndef ES_APP_ONLINE_ONLINE_PROFILE_H
#define ES_APP_ONLINE_ONLINE_PROFILE_H

#include <cstddef>
#include <optional>
#include <string>

// Who the player is online: a free name, a picture, and a friend code that nobody else has. Kept on this computer, with the
// secret key that the code is made from (rust/es-utils/src/online.rs).
struct OnlineProfile
{
	std::string name;
	size_t avatar = 0;
	size_t color = 0;   // behind the avatar
	std::string friendCode;

	// Nothing when the player did not choose a name yet
	static std::optional<OnlineProfile> load();

	// For somebody new. Makes their key, or keeps the one of this computer
	static OnlineProfile create();

	void save() const;

	// Forgets the player: the next one has another key
	static void erase();

	std::string avatarFile() const;
	unsigned int background() const;

	static size_t colorCount();

	// As it is kept, or nothing when it is too short
	static std::string cleanName(const std::string& typed);
};

#endif   // ES_APP_ONLINE_ONLINE_PROFILE_H
