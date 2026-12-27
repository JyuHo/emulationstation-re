// The games and the disk given to Rust, that writes the gamelists (es-utils/src/gamelist.rs), and the file of one game
#include "Gamelist.h"
#include "GamelistGames.h"
#include "GamelistInternal.h"

#include "FileData.h"
#include "Log.h"
#include "MetaDataInternal.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void canonical(EsText path, EsText folder, void* out, EsAppend append)
	{
		const std::string whole = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(text(path), text(folder), true));
		append(out, view(whole).data, whole.size());
	}

	void writeLine(EsText line)
	{
		LOG(LogInfo) << text(line);
	}
}   // namespace

GamelistGames::GamelistGames(const std::vector<FileData*>& files)
{
	mPaths.reserve(files.size() * 2);   // so that the texts stay in place
	mGames.reserve(files.size());
	for (FileData* file : files)
	{
		const std::string& path = mPaths.emplace_back(file->getPath());
		const std::string& whole = mPaths.emplace_back(Utils::FileSystem::getCanonicalPath(path));
		mGames.push_back({ file->getMetadata().fields(), view(path), view(whole), view(file->getDisplayName()), file->getType() == FOLDER });
	}
}

EsGamelistHost gamelistHost()
{
	return { MetaDataDetail::host(), canonical, writeLine };
}

bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	if (system == nullptr)
		return false;

	Utils::Xml::Document doc;
	Utils::Xml::Node root = doc.root().appendChild("gameList");

	root.addAttribute("parentHash", std::to_string(system->getGamelistHash()));

	const GamelistGames game({ file });
	const EsText wholeFrom = view(system->getStartPath());
	const EsMetadataHost host = MetaDataDetail::host();
	if (es_gamelist_add(root.document(), root.index(), game.get().items, view(system->getStartPath()), fullPaths ? &wholeFrom : nullptr, &host))
	{
		std::string folder = Utils::FileSystem::getParent(fileName);
		if (!Utils::FileSystem::exists(folder))
			Utils::FileSystem::createDirectory(folder);

		if (!doc.save(fileName, true))
		{
			LOG(LogError) << "Error saving metadata to \"" << fileName << "\" (for system " << system->getName() << ")!";
			return false;
		}

		return true;
	}

	return false;
}
