// Writing side of the keyboard mapping files. The text is written in Rust: rust/es-utils/src/keyboard.rs.
#include "KeyboardMapping.h"

#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <list>
#include <string>
#include <vector>

void KeyMappingFile::deleteFile()
{
	if (!path.empty() && Utils::FileSystem::exists(path))
		Utils::FileSystem::removeFile(path);
}

void KeyMappingFile::save(const std::string& fileName)
{
	using Utils::RustText::view;

	std::list<std::vector<EsText>> names;   // the mappings point to them
	const auto list = [&names](const std::set<std::string>& texts) -> EsTexts
	{
		const std::vector<EsText>& views = names.emplace_back(Utils::RustText::views(texts));
		return { views.data(), views.size() };
	};

	std::vector<EsKeyMapping> mappings;
	for (size_t player = 0; player < players.size(); ++player)
		for (const KeyMapping& mapping : players[player].mappings)
			mappings.push_back({ player, list(mapping.triggers), view(mapping.type), view(mapping.mode), list(mapping.targets), view(mapping.description) });

	std::string data;
	es_keyboard_write({ mappings.data(), mappings.size() }, &data, Utils::RustText::append);

	if (!Utils::FileSystem::isDirectory(Utils::FileSystem::getParent(path)))
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));

	if (fileName.empty())
	{
		if (!path.empty())
			Utils::FileSystem::writeAllText(path, data);
	}
	else
		Utils::FileSystem::writeAllText(fileName, data);
}
