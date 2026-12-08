#pragma once
#ifndef ES_APP_SAVE_STATE_CONFIG_TOKENS_H
#define ES_APP_SAVE_STATE_CONFIG_TOKENS_H

#include <string>

// The regex group for a {{token}} in a save-state file pattern. An empty
// string means the token is unknown and must be matched literally.
std::string stateTokenPattern(const std::string& token);

#endif
