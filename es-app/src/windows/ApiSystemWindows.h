#pragma once

#include <string>
#include <vector>

// The commands that Windows runs itself for the menus (windows/ApiSystemWindows.cpp):
// the network check of the settings and the lines of the system information page.
bool windowsPing();
std::vector<std::string> windowsSystemInformations();
