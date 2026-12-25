// Read side of a loaded mapping: a combination compares by its set of triggers, and a target is
// printed as the key name the UI shows, with the mouse buttons prefixed by "MOUSE".
#include "KeyboardMapping.h"

#include "es_rust.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <set>
#include <string>
#include <vector>

bool KeyMappingFile::KeyMapping::triggerEquals(const std::string& names)
{
	std::set<std::string> test;

	for (const auto& s : Utils::String::splitAny(names, " +"))
		if (!Utils::String::trim(s).empty())
			test.insert(Utils::String::trim(s));

	if (test.size() == 0)
		return false;

	if (test.size() != triggers.size())
		return false;

	for (const auto& t : test)
	{
		if (triggers.find(t) == triggers.cend())
			return false;
	}

	return true;
}

std::string KeyMappingFile::KeyMapping::toTargetString()
{
	const std::vector<EsText> names = Utils::RustText::views(targets);
	std::string text;
	es_keyboard_describe(Utils::RustText::view(type), { names.data(), names.size() }, &text, Utils::RustText::append);
	return text;
}

KeyMappingFile::KeyMapping KeyMappingFile::getKeyMapping(int player, const std::string& trigger)
{
	KeyMappingFile::KeyMapping empty;
	if (trigger.empty())
		return empty;

	if (player >= (int)players.size())
		return empty;

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->triggerEquals(trigger))
			return (*it);

	return empty;
}

std::vector<KeyMappingFile::KeyMapping> KeyMappingFile::getPlayerMappings(int player)
{
	if (player >= (int)players.size())
		return std::vector<KeyMappingFile::KeyMapping>();

	PlayerMapping& pm = players[player];
	return pm.mappings;
}

std::string KeyMappingFile::getMappingDescription(int player, const std::string& trigger)
{
	if (trigger.empty())
		return "";

	if (player >= (int)players.size())
		return "";

	PlayerMapping& pm = players[player];

	for (auto it = pm.mappings.begin(); it != pm.mappings.end(); ++it)
		if (it->triggerEquals(trigger))
			return it->description;

	return "";
}
