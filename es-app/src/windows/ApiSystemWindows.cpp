// What Windows tells about itself for the settings menus: the network check and the information page.
#include "windows/ApiSystemWindows.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "windows/SystemInformationValues.h"

#include <string>
#include <vector>

bool windowsPing()
{
	const char* hosts[] = { "8.8.8.8", "1.1.1.1", "9.9.9.9" };
	for (const char* host : hosts)
	{
		const std::vector<std::string> command = { "ping.exe", "-n", "1", "-w", "2000", host };
		std::vector<EsText> arguments;
		for (const std::string& argument : command)
			arguments.push_back(Utils::RustText::view(argument));
		std::vector<std::string> output;
		const int code = es_program_run({ arguments.data(), arguments.size() }, false, &output, Utils::RustText::addItem);

		// Windows ping answers 0 even for "Destination host unreachable"; a real reply carries its TTL
		bool replied = false;
		for (const std::string& line : output)
			if (line.find("TTL=") != std::string::npos || line.find("ttl=") != std::string::npos)
				replied = true;
		if (code == 0 && replied)
			return true;
		LOG(LogDebug) << "ApiSystem::ping: ping.exe " << host << " failed (" << code << ")";
	}
	return false;
}

std::vector<std::string> windowsSystemInformations()
{
	std::vector<std::string> lines;
	lines.push_back("OS: " + windowsVersionText());

	const std::string cpu = windowsProcessorText();
	if (!cpu.empty())
		lines.push_back("CPU: " + cpu);
	const std::string ram = windowsMemoryText();
	if (!ram.empty())
		lines.push_back("RAM: " + ram);
	const std::string gpu = windowsGraphicsText();
	if (!gpu.empty())
		lines.push_back("GPU: " + gpu);
	return lines;
}
