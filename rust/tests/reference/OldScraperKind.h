#pragma once

// The old C++ scraper capabilities and name resolution, copied from the files named in the .cpp.
// Plain values replace Settings and the scraper objects.

#include <cstdint>
#include <set>
#include <string>

namespace OldScraperKind
{
	std::set<int> supportedMedias(int kind);
	bool isMediaSupported(int kind, int media);
	uint32_t mediaSet(int kind);
	std::string resolveName(const std::string& requested, const std::string& configured);
}   // namespace OldScraperKind
