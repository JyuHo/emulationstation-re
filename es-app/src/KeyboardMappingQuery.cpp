// What the menus show of a mapping: its keys, with the buttons of the mouse prefixed by "MOUSE", and the stick that moves
// the mouse.
#include "KeyboardMapping.h"

#include "es_rust.h"
#include "utils/RustTexts.h"
#include "utils/RustText.h"
#include "KeyboardMappingViews.h"

std::string KeyMappingFile::KeyMapping::toTargetString() const
{
	const std::vector<EsText> names = Utils::RustText::views(targets);
	std::string text;
	es_keyboard_describe(Utils::RustText::view(type), { names.data(), names.size() }, &text, Utils::RustText::append);
	return text;
}

KeyMappingFile::PlayerMapping KeyMappingFile::getPlayer(size_t player) const
{
	return player < players.size() ? players[player] : PlayerMapping();
}

std::string KeyMappingFile::getMouseMapping(size_t player) const
{
	KeyMappingViews mappings;
	const KeyMappingFile::PlayerMapping current = getPlayer(player);
	mappings.add(0, current);
	std::string text;
	if (es_keyboard_mouse_mapping(mappings.get(), &text, Utils::RustText::append))
		return text;
	return "";
}
