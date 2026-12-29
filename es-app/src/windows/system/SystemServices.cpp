// The programs these services use do not exist on Windows: their menus are not shown.
#include "system/SystemServices.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace SystemServices
{
	bool hasCommand(const std::string& name)
	{
		return es_program_exists(Utils::RustText::view(name));
	}

	int run(const std::vector<std::string>& argv, std::string* output)
	{
		std::vector<EsText> arguments;
		for (const std::string& arg : argv)
			arguments.push_back(Utils::RustText::view(arg));
		std::vector<std::string> lines;
		const int code = es_program_run({ arguments.data(), arguments.size() }, false, &lines, Utils::RustText::addItem);
		if (output != nullptr)
		{
			output->clear();
			for (const std::string& line : lines)
				output->append(line).append("\n");
		}
		return code;
	}
}   // namespace SystemServices
