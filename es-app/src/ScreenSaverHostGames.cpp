// The systems, the games and their decorations as the Rust screensaver sees them.
#include "ScreenSaverHostInternal.h"

#include "FileData.h"
#include "PlatformId.h"
#include "SystemData.h"
#include "es_rust_screensaver.h"
#include "guis/GuiMenu.h"
#include "utils/RustText.h"

#include <cstdint>
#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{

	FileData* gameFromId(uint64_t game) noexcept
	{
		return reinterpret_cast<FileData*>(static_cast<uintptr_t>(game));
	}

	void systems(void*, void* out, EsSaverAddSystem add) noexcept
	{
		for (SystemData* system : SystemData::sSystemVector)
			add(out, reinterpret_cast<uint64_t>(system), system->isGameSystem(), system->isCollection(),
			    system->hasPlatformId(PlatformIds::IMAGEVIEWER), system->hasPlatformId(PlatformIds::PLATFORM_IGNORE));
	}

	void filesRecursive(void*, uint64_t systemId, void* out, EsSaverAddGame add) noexcept
	{
		SystemData* system = reinterpret_cast<SystemData*>(static_cast<uintptr_t>(systemId));
		if (system == nullptr || system->getRootFolder() == nullptr)
			return;
		const std::vector<FileData*> games = system->getRootFolder()->getFilesRecursive(GAME, true);
		for (FileData* game : games)
			add(out, reinterpret_cast<uint64_t>(game));
	}

	void gameVideoPath(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			screenSaverHostGive(file->getVideoPath(), out, append);
	}

	void gameImagePath(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			screenSaverHostGive(file->getImagePath(), out, append);
	}

	void gameMarqueePath(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			screenSaverHostGive(file->getMarqueePath(), out, append);
	}

	void gamePath(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			screenSaverHostGive(file->getPath(), out, append);
	}

	void gameName(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			screenSaverHostGive(file->getName(), out, append);
	}

	void gameSystemName(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			if (SystemData* system = file->getSystem())
				screenSaverHostGive(system->getName(), out, append);
	}

	void gameSystemFullName(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			if (SystemData* system = file->getSystem())
				screenSaverHostGive(system->getFullName(), out, append);
	}

	void gameSourceSystemName(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			if (FileData* source = file->getSourceFileData())
				if (SystemData* system = source->getSystem())
					screenSaverHostGive(system->getName(), out, append);
	}

	void gameSourceSystemFullName(void*, uint64_t game, void* out, EsAppend append) noexcept
	{
		if (FileData* file = gameFromId(game))
			if (FileData* source = file->getSourceFileData())
				if (SystemData* system = source->getSystem())
					screenSaverHostGive(system->getFullName(), out, append);
	}

	bool gameIsRemote(void*, uint64_t game) noexcept
	{
		FileData* file = gameFromId(game);
		return file != nullptr && file->isRemote();
	}

	void decorationSets(void*, uint64_t game, void* out, EsSaverAddDecoration add) noexcept
	{
		FileData* file = gameFromId(game);
		if (file == nullptr || file->getSystem() == nullptr)
			return;
		const std::vector<DecorationSetInfo> sets = GuiMenu::getDecorationsSets(file->getSystem());
		for (const DecorationSetInfo& set : sets)
			add(out, view(set.name), view(set.path), view(set.imageUrl));
	}
}   // namespace

void screenSaverHostFillGames(EsSaverHost& host)
{
	host.systems = systems;
	host.filesRecursive = filesRecursive;
	host.gameVideoPath = gameVideoPath;
	host.gameImagePath = gameImagePath;
	host.gameMarqueePath = gameMarqueePath;
	host.gamePath = gamePath;
	host.gameName = gameName;
	host.gameSystemName = gameSystemName;
	host.gameSystemFullName = gameSystemFullName;
	host.gameSourceSystemName = gameSourceSystemName;
	host.gameSourceSystemFullName = gameSourceSystemFullName;
	host.gameIsRemote = gameIsRemote;
	host.decorationSets = decorationSets;
}
