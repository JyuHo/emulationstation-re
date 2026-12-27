#include "KeyboardMappingViews.h"

#include "utils/RustTexts.h"

using Utils::RustText::text;
using Utils::RustText::view;

EsTexts KeyMappingViews::list(const std::set<std::string>& texts)
{
	const std::vector<EsText>& views = mNames.emplace_back(Utils::RustText::views(texts));
	return { views.data(), views.size() };
}

void KeyMappingViews::add(size_t player, const KeyMappingFile::PlayerMapping& mappings)
{
	for (const auto& mapping : mappings.mappings)
		mMappings.push_back({ player, list(mapping.triggers), view(mapping.type), view(mapping.mode), list(mapping.targets), view(mapping.description) });
}

static std::set<std::string> names(const EsTexts& list)
{
	const std::vector<std::string> texts = Utils::RustText::texts(list);
	return { texts.cbegin(), texts.cend() };
}

void addKeyMapping(void* file, const EsKeyMapping* mapping) noexcept
{
	auto& players = static_cast<KeyMappingFile*>(file)->players;
	if (players.size() <= mapping->player)
		players.resize(mapping->player + 1);

	players[mapping->player].mappings.push_back({ names(mapping->triggers), text(mapping->kind), text(mapping->mode), names(mapping->targets), text(mapping->description) });
}
