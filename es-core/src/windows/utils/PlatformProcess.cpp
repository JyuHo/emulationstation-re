#include "utils/Platform.h"

#include "Log.h"

namespace Utils
{
	namespace Platform
	{
		ProcessStartInfo::ProcessStartInfo()
		{
			window = nullptr;
			waitForExit = true;
			showWindow = true;
			stderrFilename = "es_launch_stderr.log";
			stdoutFilename = "es_launch_stdout.log";
		}

		ProcessStartInfo::ProcessStartInfo(const std::string& cmd)
		    : ProcessStartInfo()
		{
			command = cmd;
		}

		// TODO: the games cannot be started on Windows yet
		int ProcessStartInfo::run() const
		{
			LOG(LogError) << "Not on Windows yet: " << command;
			return 1;
		}
	}   // namespace Platform
}   // namespace Utils
