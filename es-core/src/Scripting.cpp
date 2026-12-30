#include "Scripting.h"
#include "Log.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/VectorEx.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include <thread>
#include <map>
#include <mutex>

using Utils::RustText::text;
using Utils::RustText::view;

using namespace Utils::Platform;

namespace Scripting
{

	void exitScriptingEngine()
	{
	}

	static void executeScript(const std::string& script, const std::string& eventName, const std::string& arg1, const std::string& arg2, const std::string& arg3)
	{
		std::string command;
		es_script_command(view(script), view(eventName), view(arg1), view(arg2), view(arg3), &command, Utils::RustText::append);

		LOG(LogDebug) << "  executing: " << script;

		ProcessStartInfo psi;
		psi.command = command;
		psi.waitForExit = (eventName == "quit");
		psi.showWindow = false;
		// Don't clobber game logs when running scripts
		psi.stderrFilename = "es_script_stderr.log";
		psi.stdoutFilename = "es_script_stdout.log";
		psi.run();
	}

	void fireEvent(const std::string& eventName, const std::string& arg1, const std::string& arg2, const std::string& arg3)
	{
		LOG(LogDebug) << "fireEvent: " << eventName << " " << arg1 << " " << arg2 << " " << arg3;

		// Process splitted paths scripts
		std::vector<std::string> scriptDirList = {
			Paths::getConfigPath() + "/scripts/" + eventName,
			Paths::getEmulationStationPath() + "/scripts/" + eventName,
			Paths::getRuntimePath() + "/scripts/" + eventName
		};

		for (auto dir : VectorHelper::distinct(scriptDirList, [](auto x)   // NOLINT
		         { return x; }))
		{
			auto scripts = Utils::FileSystem::getDirContent(dir);
			for (auto script : scripts)   // NOLINT
			{
				executeScript(script, "", arg1, arg2, arg3);
			}
		}

		// Process single scripts. This type of scripts are called with the event name as 1st arg
		std::vector<std::string> paths = {
			Paths::getConfigPath() + "/scripts",
			Paths::getEmulationStationPath() + "/scripts",
			Paths::getRuntimePath() + "/scripts"
		};

		for (auto dir : VectorHelper::distinct(paths, [](auto x)   // NOLINT
		         { return x; }))
		{
			if (!Utils::FileSystem::exists(dir))
				continue;

			for (auto script : Utils::FileSystem::getDirectoryFiles(dir))   // NOLINT
			{
				if (script.directory)
					continue;

				if (!es_script_supported(view(script.path)))
					continue;

				executeScript(script.path, eventName, arg1, arg2, arg3);
			}
		}
	}
}   // namespace Scripting
