#pragma once
#ifndef ES_APP_ONLINE_ONLINE_PROFILE_H
#define ES_APP_ONLINE_ONLINE_PROFILE_H

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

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

	std::string avatarFile() const;
	unsigned int background() const;

	// The names of the pictures, translated
	static std::vector<std::string> avatars();
	static size_t colorCount();

	// As it is kept, or nothing when it is too short
	static std::string cleanName(const std::string& typed);
};

#endif   // ES_APP_ONLINE_ONLINE_PROFILE_H
