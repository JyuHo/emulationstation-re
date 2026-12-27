#pragma once
#ifndef ES_APP_GUIS_CHOSEN_PADS_H
#define ES_APP_GUIS_CHOSEN_PADS_H

#include <vector>

class InputConfig;

// The pad that each player chose, if it is plugged in, by the rules of InputManager::computePlayersConfigs: the one at the
// same place, or else one of the same model, or else one of the same name.
std::vector<InputConfig*> findChosenPads(const std::vector<InputConfig*>& pads);

#endif   // ES_APP_GUIS_CHOSEN_PADS_H
