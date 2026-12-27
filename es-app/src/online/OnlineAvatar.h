#pragma once
#ifndef ES_APP_ONLINE_ONLINE_AVATAR_H
#define ES_APP_ONLINE_ONLINE_AVATAR_H

#include <cstddef>
#include <string>
#include <vector>

// The pictures of the players, in resources/online. A name like "ninja" is what the settings and the server keep, as the
// order can change.
namespace OnlineAvatar
{
	std::string name(size_t avatar);

	// The first one when the name is unknown
	size_t find(const std::string& name);

	// Nothing when this ES does not have it: the name can come from the server
	std::string file(const std::string& name);

	// Translated, for the player
	std::vector<std::string> labels();
}   // namespace OnlineAvatar

#endif   // ES_APP_ONLINE_ONLINE_AVATAR_H
