#include "SaveStateConfigFile.h"

#include <cstdlib>
#include <memory>

std::shared_ptr<SaveStateConfig> SaveStateConfig::Pcsx2()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "pcsx2";
	config->core = "pcsx2";
	config->gameKey = "ps2";
	config->directory = "{{system}}/pcsx2/sstates";
	config->file = "{{ps2serial}} ({{crc}}).{{slot00}}.p2s";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 3;
	config->extraGroup = 2;
	config->incremental = false;
	config->autosave = false;
	config->racommands = false;
	config->SetupRegEx();
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Dolphin()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "dolphin";
	config->core = "dolphin";
	config->gameKey = "dolphin";
	config->directory = "dolphin/StateSaves";
	config->file = "{{dolphinid}}.s{{slot00}}";
	config->image = "";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = false;
	config->autosave = true;
	config->autosave_file = "{{dolphinid}}.sav";
	config->autosave_image = "";
	config->racommands = false;
	config->SetupRegEx();
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::DuckStation()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "duckstation";
	config->gameKey = "ps1";
	config->directory = "{{system}}/duckstation";
	config->file = "{{ps1serial}}_{{slot0}}.sav";
	config->image = "{{ps1serial}}_{{slot0}}.sav.png";
	config->nofileextension = false;
	config->firstslot = 1;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = true;
	config->autosave = true;
	config->autosave_file = "{{ps1serial}}_resume.sav";
	config->autosave_image = "{{ps1serial}}_resume.sav.png";
	config->racommands = false;
	config->SetupRegEx();
	return config;
}

static std::string escapeRegex(const std::string& text)
{
	std::string result;
	for (char c : text)
	{
		if (std::string("\\^$.|?*+()[]{}").find(c) != std::string::npos)
			result += '\\';
		result += c;
	}
	return result;
}

static std::regex buildStateRegex(const std::string& pattern)
{
	std::string result = "^";
	size_t pos = 0;

	while (pos < pattern.size())
	{
		const size_t start = pattern.find("{{", pos);
		if (start == std::string::npos)
		{
			result += escapeRegex(pattern.substr(pos));
			break;
		}

		result += escapeRegex(pattern.substr(pos, start - pos));

		const size_t end = pattern.find("}}", start + 2);
		if (end == std::string::npos)
		{
			result += escapeRegex(pattern.substr(start));
			break;
		}

		const std::string token = pattern.substr(start + 2, end - start - 2);
		if (token == "romfilename" || token == "gamekey" || token == "ps2serial" || token == "ps1serial" || token == "dolphinid")
			result += "(.*)";
		else if (token == "crc")
			result += "([0-9A-Fa-f]{8})";
		else if (token == "slot")
			result += "($|[0-9]+)";
		else if (token == "slot0")
			result += "([0-9]+)";
		else if (token == "slot00" || token == "slot2d")
			result += "([0-9]{2})";
		else
			result += escapeRegex(pattern.substr(start, end + 2 - start));

		pos = end + 2;
	}

	result.push_back('$');
	return std::regex(result);
}

void SaveStateConfig::SetupRegEx()
{
	if (!this->file.empty())
		this->slotFileRegEx = buildStateRegex(this->file);

	if (autosave && !autosave_file.empty())
		this->autoFileRegEx = buildStateRegex(autosave_file);
}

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
