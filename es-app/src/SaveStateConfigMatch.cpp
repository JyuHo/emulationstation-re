#include "SaveStateConfigFile.h"

#include "utils/RustText.h"

#include <cstdlib>
#include <string>
#include <vector>

using Utils::RustText::view;

// The parts of a file name for a pattern of the layout: the whole name, then what each {{token}} stands for. Empty if
// the name does not have this form.
static std::vector<std::string> readName(const std::string& pattern, const std::string& name)
{
	std::vector<std::string> parts;
	es_state_name_read(view(pattern), view(name), &parts, Utils::RustText::addItem);
	return parts;
}

bool SaveStateConfig::matchSlotFile(const std::string& filename, std::string& romName, int& slot, std::string* extra)
{
	if (file.empty())
		return false;

	const std::vector<std::string> parts = readName(file, filename);
	if (parts.size() <= static_cast<size_t>(romGroup) || parts.size() <= static_cast<size_t>(slotGroup))
		return false;

	romName = parts[romGroup];
	slot = static_cast<int>(std::strtol(parts[slotGroup].c_str(), nullptr, 10));

	if (extra != nullptr)
		*extra = extraGroup > 0 && parts.size() > static_cast<size_t>(extraGroup) ? parts[extraGroup] : "";

	return !romName.empty();
}

bool SaveStateConfig::matchAutoFile(const std::string& filename, std::string& romName)
{
	if (!autosave || autosave_file.empty())
		return false;

	const std::vector<std::string> parts = readName(autosave_file, filename);
	if (parts.size() < 2)
		return false;

	romName = parts[1];
	return !romName.empty();
}
