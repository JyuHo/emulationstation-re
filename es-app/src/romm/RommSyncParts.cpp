#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <set>
#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::view;

	// ---------------------------------------------------------------------------------------------
	// Multi-file games
	//
	// RomM stores a game as a rom plus its files. Depending on the system, the game is a playlist
	// (m3u), a folder whose name carries the extension (dos, ps3...), or a sheet beside its tracks.
	// The rules here only classify; downloading and naming live in the downloader, and the same
	// decisions are reused for games already on the device. They are in Rust: rust/es-utils/src/romm_files.rs.
	// ---------------------------------------------------------------------------------------------

	std::string lowerExtension(const std::string& name)
	{
		return Utils::String::toLower(Utils::FileSystem::getExtension(name));
	}

	// A path from the server, relative to the game folder: never outside it. The downloader trusts
	// these paths when it joins them to the destination, so ".." and absolute paths are rejected.
	bool safeRelativePath(const std::string& path)
	{
		return es_romm_is_safe(view(path));
	}

	// The files that make the game, without the manuals, the patches... False: one of them has no id, or
	// a path outside the folder of the game.
	static bool readParts(const Utils::Json::Value& files, const std::string& romFolder, std::vector<CatalogRecord::Part>& parts,
	    std::vector<Utils::Json::Value>& kept)
	{
		for (const Utils::Json::Value& file : files.children())
		{
			std::string category = Utils::String::toLower(Json::str(file, "category"));
			if (NOT_PLAYABLE.find(category) != NOT_PLAYABLE.cend())
				continue;

			// Path inside the game folder: <rom folder>/<sub folders>/<file>
			std::string full = Json::str(file, "full_path");

			CatalogRecord::Part p;
			p.id = Json::smallInteger(file, "id", 0);
			p.path = Utils::String::startsWith(full, romFolder + "/") ? full.substr(romFolder.size() + 1) : Json::str(file, "file_name");
			p.size = Json::integer(file, "file_size_bytes", 0);

			if (p.id <= 0 || !safeRelativePath(p.path))
				return false;

			parts.push_back(p);
			kept.push_back(file);
		}

		return true;
	}

	static void addDisc(void* out, uint32_t disc) noexcept
	{
		static_cast<std::vector<uint32_t>*>(out)->push_back(disc);
	}

	// A multi-file game as one ES entry: a playlist (A) or a folder game (B). False: not supported
	// (skipped). "C" covers a sheet (cue/gdi...) the system loads at the top with its tracks beside
	// it, which is how cue+bin games are usually kept locally.
	bool buildMultiFile(const Utils::Json::Value& rom, const Utils::Json::Value& files, CatalogRecord& r, Utils::Json::Value& firstFile)
	{
		std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
		std::string name = Utils::FileSystem::getFileName(Json::str(rom, "fs_name"));
		std::string romFolder = Json::str(rom, "full_path");
		std::vector<Utils::Json::Value> kept;
		if (extensions.empty() || name.empty() || romFolder.empty() || !readParts(files, romFolder, r.parts, kept) || kept.empty())
			return false;

		std::vector<EsText> accepted;
		for (auto& extension : extensions)
			accepted.push_back(view(extension));

		std::vector<EsText> paths;
		for (auto& part : r.parts)
			paths.push_back(view(part.path));

		std::vector<uint32_t> discs;
		const EsRommGame game = es_romm_game(view(r.system), view(name), { accepted.data(), accepted.size() },
		    { paths.data(), paths.size() }, &discs, addDisc);

		firstFile = kept.front();
		switch (game.kind)
		{
		case ES_ROMM_PLAYLIST:
			r.kind = "m3u";
			r.folderName = name;
			r.fileName = name + ".m3u";
			for (uint32_t disc : discs)
				r.discs.push_back(r.parts[disc].path);
			return true;

		case ES_ROMM_FOLDER:
			r.kind = "folder";
			r.fileName = name + Utils::RustText::text(game.extension);
			r.folderName = r.fileName;
			return true;

		case ES_ROMM_FILE:
		{
			// Its updates and its DLC stay in RomM
			const CatalogRecord::Part single = r.parts[game.file];
			r.parts.clear();
			r.fileId = single.id;
			r.fileName = Utils::FileSystem::getFileName(single.path);
			r.size = single.size;
			firstFile = kept[game.file];
			return true;
		}

		case ES_ROMM_SHEET:
			r.kind = "sheet";
			r.fileName = Utils::FileSystem::getFileName(r.parts[game.file].path);
			r.folderName = Utils::FileSystem::getStem(r.fileName);   // where it is downloaded first
			firstFile = kept[game.file];
			return true;

		default:
			return false;
		}
	}

}   // namespace Romm
