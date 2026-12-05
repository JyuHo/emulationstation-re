#include "SaveStateConfigFile.h"

#include <cstdlib>
#include <regex>
#include <string>

bool SaveStateConfig::matchSlotFile(const std::string& filename, std::string& romName, int& slot, std::string* extra)
{
	if (file.empty())
		return false;

	std::cmatch matches;
	if (!std::regex_match(filename.c_str(), matches, slotFileRegEx))
		return false;

	if (matches.size() - 1 < (size_t)romGroup)
		return false;

	romName = matches[romGroup];

	if (matches.size() - 1 < (size_t)slotGroup)
		return false;

	slot = matches[slotGroup].str().empty() ? 0 : static_cast<int>(std::strtol(matches[slotGroup].str().c_str(), nullptr, 10));

	if (extra != nullptr)
		extra->clear();
	if (extra != nullptr && extraGroup > 0 && matches.size() - 1 >= (size_t)extraGroup)
		*extra = matches[extraGroup];

	return !romName.empty();
}

bool SaveStateConfig::matchAutoFile(const std::string& filename, std::string& romName)
{
	if (!autosave || autosave_file.empty())
		return false;

	std::cmatch matches;
	if (std::regex_match(filename.c_str(), matches, autoFileRegEx))
	{
		if (matches.size() - 1 < 1)
			return false;

		romName = matches[1];
		return !romName.empty();
	}

	return false;
}
