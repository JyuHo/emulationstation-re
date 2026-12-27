// Writing side of the keyboard mapping files. The text is written in Rust: rust/es-utils/src/keyboard.rs.
#include "KeyboardMappingViews.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>

void KeyMappingFile::deleteFile()
{
	if (!path.empty() && Utils::FileSystem::exists(path))
		Utils::FileSystem::removeFile(path);
}

void KeyMappingFile::save(const std::string& fileName)
{
	KeyMappingViews mappings;
	for (size_t player = 0; player < players.size(); ++player)
		mappings.add(player, players[player]);

	std::string data;
	es_keyboard_write(mappings.get(), &data, Utils::RustText::append);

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
