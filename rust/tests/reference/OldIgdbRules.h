#pragma once

// The old C++ request rules of IGDB, copied from the files and tag named in the .cpp.
// Settings and SystemData are replaced by plain values.

#include <string>
#include <utility>
#include <vector>

namespace OldIgdbRules
{
	extern const char* const TOKEN_URL;
	extern const char* const API_URL;

	std::vector<std::string> tokenHeaders();
	std::vector<std::string> requestHeaders(const std::string& clientId, const std::string& token);
	bool tokenRequest(const std::string& clientId, const std::string& secret, std::string& body);
	std::string cleanName(const std::string& nameOverride, const std::string& stem);
	std::vector<std::string> searchQueries(const std::string& nameOverride, const std::string& stem, const std::vector<std::string>& platformNumbers);
}   // namespace OldIgdbRules
