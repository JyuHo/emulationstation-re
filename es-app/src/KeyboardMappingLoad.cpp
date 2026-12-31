// Reading side of the keyboard mapping files: the JSON file is the native format, and P2K is the text format of the
// arcade profiles. Both keep only the mappings that have a trigger and a target, so a truncated or unknown line is
// ignored instead of breaking the whole profile. The rules are in Rust: rust/es-utils/src/keyboard.rs.
#include "KeyboardMappingViews.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::view;

KeyMappingFile KeyMappingFile::load(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	if (!Utils::FileSystem::exists(fileName))
		return ret;

	const std::string json = Utils::FileSystem::readAllText(fileName);
	const size_t count = es_keyboard_read(view(json), &ret, addKeyMapping);
	if (count == 0)
		LOG(LogError) << "KeyMappingFile - Error parsing JSON.";

	ret.players.resize(count);
	return ret;
}

bool KeyMappingFile::isValid()
{
	KeyMappingViews mappings;
	for (size_t player = 0; player < players.size(); ++player)
		mappings.add(player, players[player]);
	return es_keyboard_is_valid(mappings.get());
}

KeyMappingFile KeyMappingFile::fromP2k(const std::string& fileName)
{
	KeyMappingFile ret;
	ret.path = fileName;

	const std::string lines = Utils::FileSystem::readAllText(fileName);
	es_keyboard_read_old(view(lines), &ret, addKeyMapping);
	return ret;
}
