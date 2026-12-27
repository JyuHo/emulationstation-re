#include "ControlCenterInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace ControlCenterDetail
{
	bool commandExists(const char* command)
	{
		return es_program_exists(Utils::RustText::view(command));
	}

	bool runProcess(const std::vector<std::string>& args)
	{
		std::vector<EsText> arguments;
		for (const std::string& arg : args)
			arguments.push_back(Utils::RustText::view(arg));
		std::string output;
		return es_program_run({ arguments.data(), arguments.size() }, false, &output, Utils::RustText::append) == 0;
	}
}   // namespace ControlCenterDetail
