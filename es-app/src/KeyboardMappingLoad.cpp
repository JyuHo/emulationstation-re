// Reading side of the keyboard mapping files: the JSON file is the native format, and P2K is the text format of the
// arcade profiles. Both keep only the mappings that have a trigger and a target, so a truncated or unknown line is
// ignored instead of breaking the whole profile. The rules are in Rust: rust/es-utils/src/keyboard.rs.
#include "KeyboardMapping.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <set>
#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

static std::set<std::string> names(const EsTexts& list)
{
	const std::vector<std::string> texts = Utils::RustText::texts(list);
	return { texts.cbegin(), texts.cend() };
}

static void addMapping(void* out, const EsKeyMapping* mapping) noexcept
{
	auto& players = static_cast<KeyMappingFile*>(out)->players;
	if (players.size() <= mapping->player)
		players.resize(mapping->player + 1);

	players[mapping->player].mappings.push_back({ names(mapping->triggers), text(mapping->kind), text(mapping->mode), names(mapping->targets), text(mapping->description) });
}

KeyMappingFile KeyMappingFile::load(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	if (!Utils::FileSystem::exists(fileName))
		return ret;

	const std::string json = Utils::FileSystem::readAllText(fileName);
	const size_t count = es_keyboard_read(view(json), &ret, addMapping);
	if (count == 0)
		LOG(LogError) << "KeyMappingFile - Error parsing JSON.";

	ret.players.resize(count);
	return ret;
}

bool KeyMappingFile::isValid()
{
	if (players.size() == 0)
		return false;

	for (const auto& p : players)
		for (const auto& m : p.mappings)
			if (m.targets.size() > 0 && m.triggers.size() > 0)
				return true;

	return false;
}

KeyMappingFile KeyMappingFile::fromP2k(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	const std::string lines = Utils::FileSystem::readAllText(fileName);
	es_keyboard_read_old(view(lines), &ret, addMapping);
	return ret;
}
