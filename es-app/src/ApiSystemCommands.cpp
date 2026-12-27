// The commands of the menus, run by a shell. See ApiSystemPrograms.cpp for those that have a name of the player.
#include "ApiSystem.h"

#include "Log.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<std::string> ApiSystem::executeEnumerationScript(const std::string command)
{
	LOG(LogDebug) << "ApiSystem::executeEnumerationScript -> " << command;

	std::vector<std::string> res;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");

	if (pipe == nullptr)
		return res;

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");
		res.push_back(std::string(line));
	}

	pclose(pipe);
	return res;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::executeScript(const std::string command, const std::function<void(const std::string)>& func)
{
	LOG(LogInfo) << "ApiSystem::executeScript -> " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");
	if (pipe == nullptr)
	{
		LOG(LogError) << "Error executing " << command;
		return std::pair<std::string, int>("Error starting command : " + command, -1);
	}

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");

		if (func != nullptr)
			func(std::string(line));
	}

	int exitCode = WEXITSTATUS(pclose(pipe));
	return std::pair<std::string, int>(line, exitCode);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::executeScript(const std::string command)
{
	LOG(LogInfo) << "Running " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	if (system(command.c_str()) == 0)
		return true;

	LOG(LogError) << "Error executing " << command;
	return false;
}
