// The games, the disk and the log, given to Rust that reads and writes the gamelists (es-utils/src/gamelist_files.rs)
#include "GamelistHost.h"

#include "FileData.h"
#include "Log.h"
#include "MetaDataInternal.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void canonical(EsText path, EsText folder, void* out, EsAppend append)
	{
		const std::string whole = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(text(path), text(folder), true));
		append(out, view(whole).data, whole.size());
	}

	void writeLine(uint8_t level, EsText line)
	{
		LOG(static_cast<LogLevel>(level)) << text(line);
	}
}   // namespace

GamelistGames::GamelistGames(const std::vector<FileData*>& files)
{
	mTexts.reserve(files.size() * 3);   // so that the texts stay in place
	mGames.reserve(files.size());
	for (FileData* file : files)
	{
		const std::string& path = mTexts.emplace_back(file->getPath());
		const std::string& whole = mTexts.emplace_back(Utils::FileSystem::getCanonicalPath(path));
		const std::string& name = mTexts.emplace_back(file->getDisplayName());
		mGames.push_back({ file->getMetadata().fields(), view(path), view(whole), view(name), file->getType() == FOLDER });
	}
}

Gamelists::Gamelists(const SystemData* system)
    : mRoot(system->getRootFolder()->getPath()),
      mHost{ MetaDataDetail::host(), canonical, writeLine, Settings::UseFileCache() },
      mLists{ view(system->getName()), view(system->getStartPath()), view(mRoot), view(Paths::getDataPath()), &mHost }
{
}
