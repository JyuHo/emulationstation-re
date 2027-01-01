#include "updates/SelfUpdater.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "es_rust_self_update.h"
#include "utils/RustText.h"
#include "Log.h"
#include "updates/UpdateChannel.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>

#ifndef ES_UPDATE_HELPER
#define ES_UPDATE_HELPER "/usr/libexec/emulationstation-re/es-re-update"
#endif

namespace
{
	bool inPath(const std::string& program)
	{
		std::string command;
		es_self_update_in_path_command(Utils::RustText::view(program), &command, Utils::RustText::append);
		return system(command.c_str()) == 0;
	}

	// Runs a shell command, gives each line it prints to onLine; returns its exit code
	int run(const std::string& command, const std::function<void(const std::string&)>& onLine)
	{
		LOG(LogInfo) << "Updates: running " << command;

		FILE* pipe = popen(command.c_str(), "r");
		if (pipe == nullptr)
			return -1;

		char buffer[1024];
		std::string line;
		while (fgets(buffer, sizeof(buffer), pipe))
		{
			line += buffer;
			if (!line.empty() && line.back() == '\n')
			{
				line.pop_back();
				onLine(line);
				line.clear();
			}
		}
		if (!line.empty())
			onLine(line);

		const int status = pclose(pipe);
		return es_self_update_exit_code(status);
	}
}   // namespace

std::string SelfUpdater::helperPath()
{
	return ES_UPDATE_HELPER;
}

std::string SelfUpdater::platform()
{
	if (access(helperPath().c_str(), X_OK) != 0)
		return "";

	std::string command;
	es_self_update_platform_command(Utils::RustText::view(helperPath()), &command, Utils::RustText::append);

	std::string output;
	run(command, [&output](const std::string& line)
	    {
		output += line;
		output += '\n'; });

	std::string result;
	es_self_update_platform(Utils::RustText::view(output), &result, Utils::RustText::append);
	return result;
}

bool SelfUpdater::canInstall(const std::string& platform)
{
	return es_self_update_can_install(Utils::RustText::view(platform), inPath("pkexec"));
}

SelfUpdater::Result SelfUpdater::install(const Progress& progress)
{
	std::string command;
	es_self_update_install_command(Utils::RustText::view(helperPath()), Utils::RustText::view(selfupdate::channel()), &command, Utils::RustText::append);

	std::string last;
	int code = run(command, [&](const std::string& line)
	    {
		last = line;
		LOG(LogInfo) << "Updates: " << line;
		if (progress)
			progress(line); });

	// pkexec: 126 when the authorization was refused, 127 when it could not authenticate
	if (es_self_update_unauthorized(code))
		return Result(_("The update was not authorized"), code);

	return Result(last, code);
}
