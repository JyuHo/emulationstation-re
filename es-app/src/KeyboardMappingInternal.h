#pragma once
#ifndef ES_APP_KEYBOARD_MAPPING_INTERNAL_H
#define ES_APP_KEYBOARD_MAPPING_INTERNAL_H

#include <string>
#include <vector>

// Modifier order of a key target: writing and displaying a combination both put the modifiers in
// this order, so the same mapping always compares and saves the same way.
extern std::vector<std::string> targetOrders;

#endif   // ES_APP_KEYBOARD_MAPPING_INTERNAL_H
