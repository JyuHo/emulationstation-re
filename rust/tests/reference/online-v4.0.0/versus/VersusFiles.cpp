#include "versus/VersusFiles.h"

#include "FileData.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::view;

VersusFiles VersusFiles::check(const Versus& versus, FileData* game)
{
	const EsVersusInfo info = es_versus_info(versus.get());
	VersusFiles files;
	files.mCore = versus.core;
	files.mCartridge = versus.cartridge;
	files.mBios = Utils::RustText::text(info.bios) + ".zip";
	files.mHasGame = game != nullptr;
	if (game == nullptr)
	{
		files.mFile = versus.cartridge.empty() ? versus.games().front() + ".zip" : versus.cartridge;
		return files;
	}
	const std::string path = game->getPath();
	files.mFile = Utils::FileSystem::getFileName(path);
	files.mState = es_versus_check(versus.get(), view(path), view(Paths::getBiosPath()), &files.mAbsent, Utils::RustText::addItem);
	return files;
}
