// The commands of the menus. The scripts of a console system do not exist on Windows.
#include "ApiSystem.h"

#include "es_rust.h"
#include "utils/RustText.h"

std::vector<std::string> ApiSystem::executeEnumerationScript(const std::string)
{
	return {};
}

std::vector<std::string> ApiSystem::executeEnumerationCommand(const std::vector<std::string>& args)
{
	std::vector<EsText> arguments;
	for (const std::string& arg : args)
		arguments.push_back(Utils::RustText::view(arg));
	std::vector<std::string> lines;
	es_program_run({ arguments.data(), arguments.size() }, false, &lines, Utils::RustText::addItem);
	return lines;
}

std::pair<std::string, int> ApiSystem::executeScript(const std::string command, const std::function<void(const std::string)>&)
{
	return { "Error starting command : " + command, -1 };
}

bool ApiSystem::executeScript(const std::string)
{
	return false;
}
