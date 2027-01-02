#include "versus/VersusCartridges.h"

#include "FileData.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>

using Utils::RustText::view;

namespace
{
	// The same console has two names
	bool isOf(SystemData* system, const std::string& console)
	{
		const auto has = [system](const std::string& name)
		{ return system->hasPlatformId(PlatformIds::getPlatformId(name.c_str())); };
		return system->isGameSystem() && !system->isCollection() && system->getRootFolder() != nullptr &&
		    (has(console) || (console == "megadrive" && has("genesis")));
	}

	// "Streets of Rage 2" for "Streets of Rage 2 (USA).zip"
	std::string title(const FileData* file)
	{
		const std::string stem = Utils::FileSystem::getStem(file->getPath());
		return Utils::String::toLower(Utils::String::trim(stem.substr(0, stem.find_first_of("(["))));
	}

	bool isRight(const Versus& versus, const FileData* file)
	{
		const std::string path = file->getPath();
		return es_versus_check(versus.get(), view(path), {}, nullptr, [](void*, const uint8_t*, size_t) {}) == EsVersusFiles::Right;
	}
}   // namespace

FileData* VersusCartridges::find(const Versus& versus)
{
	auto names = versus.games();
	std::ranges::transform(names, names.begin(), Utils::String::toLower);
	FileData* near = nullptr;
	for (SystemData* system : SystemData::sSystemVector)
	{
		if (!isOf(system, versus.system))
			continue;
		for (FileData* file : system->getRootFolder()->getFilesRecursive(GAME))
		{
			if (file->isRemote())
				continue;
			if (isRight(versus, file))
				return file;
			if (near == nullptr && std::ranges::find(names, title(file)) != names.cend())
				near = file;
		}
	}
	return near;
}
