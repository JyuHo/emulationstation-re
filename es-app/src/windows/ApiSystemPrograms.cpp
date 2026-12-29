#include "ApiSystem.h"

#include "es_rust.h"
#include "utils/RustText.h"

std::vector<std::string> ApiSystem::executeEnumerationCommand(const std::vector<std::string>& args)
{
	std::vector<EsText> arguments;
	for (const std::string& arg : args)
		arguments.push_back(Utils::RustText::view(arg));
	std::vector<std::string> lines;
	es_program_run({ arguments.data(), arguments.size() }, false, &lines, Utils::RustText::addItem);
	return lines;
}
