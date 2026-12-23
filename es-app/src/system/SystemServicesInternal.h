#pragma once
#ifndef ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
#define ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H

#include "utils/JsonDocument.h"

#include <sys/types.h>

#include <string>
#include <vector>

// Helpers shared by the service files: process spawning and output reading, and the small parsers
// each command-line tool needs (nmcli escaping, bluetoothctl key: value lines, pactl JSON).
namespace SystemServices
{
	namespace Detail
	{
		// Output text as lines, without the empty ones and without trailing '\r'.
		std::vector<std::string> lines(const std::string& text);
		std::string firstLine(const std::string& text);

		// Starts argv[0] from $PATH with stdout on a pipe (or /dev/null when outFd is null).
		pid_t spawn(const std::vector<std::string>& argv, int* outFd);
		int waitFor(pid_t pid);

		// nmcli --terse escapes ':' and '\' inside a field with a backslash.
		std::vector<std::string> splitTerse(const std::string& line);

		bool parseJson(const std::string& text, Utils::Json::Document& doc);
		std::string jsonString(const Utils::Json::Value& object, const char* key);

		// Escapes the characters that cannot appear in an XML attribute.
		std::string xmlEscape(const std::string& text);
	}   // namespace Detail
}   // namespace SystemServices

#endif   // ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
