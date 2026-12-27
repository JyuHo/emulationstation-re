// Changes the mappings of a player. The rules are in Rust: rust/es-utils/src/key_editor.rs.
#include "KeyboardMappingViews.h"

#include "utils/RustTexts.h"

using Utils::RustText::view;

// call: gives the mappings of the player after the change, and tells whether there is one
template <typename Call>
bool KeyMappingFile::change(size_t player, const Call& call)
{
	KeyMappingFile changed;
	KeyMappingViews mappings;
	const PlayerMapping current = getPlayer(player);
	mappings.add(0, current);
	if (!call(mappings.get(), &changed))
		return false;

	if (players.size() <= player)
		players.resize(player + 1);
	players[player] = changed.getPlayer(0);
	return true;
}

bool KeyMappingFile::setKeys(size_t player, const std::string& buttons, const std::set<std::string>& keys)
{
	const auto texts = Utils::RustText::views(keys);
	return change(player, [&](EsKeyMappings mappings, void* out)
	    { return es_key_set_keys(mappings, view(buttons), { texts.data(), texts.size() }, out, addKeyMapping); });
}

bool KeyMappingFile::setDescription(size_t player, const std::string& buttons, const std::string& description)
{
	return change(player, [&](EsKeyMappings mappings, void* out)
	    { return es_key_describe(mappings, view(buttons), view(description), out, addKeyMapping); });
}

bool KeyMappingFile::setMouseMapping(size_t player, const std::string& stick)
{
	return change(player, [&](EsKeyMappings mappings, void* out)
	    { return es_key_set_mouse(mappings, view(stick), out, addKeyMapping); });
}
