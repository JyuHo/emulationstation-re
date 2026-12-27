// The commands of the menus. The scripts of a console system do not exist on Windows.
#include "ApiSystem.h"

std::vector<std::string> ApiSystem::executeEnumerationScript(const std::string)
{
	return {};
}

std::pair<std::string, int> ApiSystem::executeScript(const std::string command, const std::function<void(const std::string)>&)
{
	return { "Error starting command : " + command, -1 };
}

bool ApiSystem::executeScript(const std::string)
{
	return false;
}
