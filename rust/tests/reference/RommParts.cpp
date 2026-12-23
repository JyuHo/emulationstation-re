// The code that RommSyncParts.cpp had before its JSON was read in Rust. Used by the parity tests only.
#include "reference/RommRecord.h"

#include "romm/RommCatalog.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"


#include <algorithm>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace Romm::Old
{
	// ---------------------------------------------------------------------------------------------
	// Multi-file games
	//
	// RomM stores a game as a rom plus its files. Depending on the system, the game is a playlist
	// (m3u), a folder whose name carries the extension (dos, ps3...), or a sheet beside its tracks.
	// The rules here only classify; downloading and naming live in the downloader, and the same
	// decisions are reused for games already on the device.
	// ---------------------------------------------------------------------------------------------

	// Same rules as RomM's playlist (utils/m3u.py): sheets that describe a disc by pointing at raw
	// tracks; those tracks are not discs on their own
	static const std::set<std::string> DESCRIPTOR_EXTENSIONS = { ".cue", ".gdi", ".ccd", ".mds" };                                           // NOLINT(bugprone-throwing-static-initialization): fixed table, allocation failure is fatal anyway
	static const std::set<std::string> COMPANION_EXTENSIONS = { ".bin", ".raw", ".img", ".sub", ".mdf", ".wav", ".ogg", ".flac", ".mp3" };   // NOLINT(bugprone-throwing-static-initialization): fixed table

	// Systems whose games are folders named <game>.<ext> (Batocera es_systems descriptions).
	// Used only when ES accepts that extension for the system.
	// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed table
	static const std::map<std::string, std::vector<std::string>> FOLDER_EXTENSIONS = {
		{ "dos", { ".pc", ".dos" } },
		{ "atarist", { ".gemdos" } },
		{ "ps3", { ".ps3" } },
		{ "daphne", { ".daphne" } },
		{ "easyrpg", { ".easyrpg" } },
		{ "thextech", { ".smbx" } },
		{ "sonicretro", { ".son" } },
	};

	std::string lowerExtension(const std::string& name)
	{
		return Utils::String::toLower(Utils::FileSystem::getExtension(name));
	}

	// "(Disc 2)", "(CD 2)", "(Disk 1 of 2)", "(Disc 2A)", "(Disc B)" -> 2, 2, 1, 2, 2; -1 when none
	static int discNumber(const std::string& fileName)
	{
		static const std::regex tag("\\((?:disc|disk|cd|disque)(?:\\s*([0-9]+)[a-z]?|\\s+([a-z]))(?:\\s+of\\s+[0-9]+)?\\)", std::regex::icase);

		std::smatch m;
		if (!std::regex_search(fileName, m, tag))
			return -1;

		if (m[1].matched)
			return atoi(m[1].str().c_str());   // NOLINT(bugprone-unchecked-string-to-number-conversion): the regex captured digits only

		return tolower(m[2].str()[0]) - 'a' + 1;
	}

	// The playlist of a multi-disc game: discs only, numbered discs first and in order, then by name
	static std::vector<std::string> playlist(const std::vector<CatalogRecord::Part>& parts)
	{
		std::vector<const CatalogRecord::Part*> discs;
		bool hasDescriptor = false;

		for (auto& p : parts)
		{
			std::string ext = lowerExtension(p.path);
			if (ext == ".m3u")
				continue;

			hasDescriptor = hasDescriptor || DESCRIPTOR_EXTENSIONS.count(ext) > 0;
			discs.push_back(&p);
		}

		if (hasDescriptor)
			discs.erase(std::remove_if(discs.begin(), discs.end(), [](const CatalogRecord::Part* p)
			                { return COMPANION_EXTENSIONS.count(lowerExtension(p->path)) > 0; }),
			    discs.end());

		std::stable_sort(discs.begin(), discs.end(), [](const CatalogRecord::Part* a, const CatalogRecord::Part* b)
		    {
			std::string an = Utils::FileSystem::getFileName(a->path), bn = Utils::FileSystem::getFileName(b->path);
			int da = discNumber(an), db = discNumber(bn);

			if ((da < 0) != (db < 0))
				return da >= 0; // numbered discs first

			if (da != db)
				return da < db;

			return an < bn; });

		std::vector<std::string> ret;
		ret.reserve(discs.size());
		for (auto p : discs)
			ret.push_back(p->path);

		return ret;
	}

	// A path from the server, relative to the game folder: never outside it. The downloader trusts
	// these paths when it joins them to the destination, so ".." and absolute paths are rejected.
	bool safeRelativePath(const std::string& path)
	{
		if (path.empty() || path[0] == '/' || path.find('\\') != std::string::npos || path.find(':') != std::string::npos)
			return false;

		for (auto& segment : Utils::String::split(path, '/', true))
			if (segment == ".." || segment == ".")
				return false;

		return true;
	}

	// A multi-file game as one ES entry: a playlist (A) or a folder game (B). False: not supported
	// (skipped). "C" covers a sheet (cue/gdi...) the system loads at the top with its tracks beside
	// it, which is how cue+bin games are usually kept locally.
	bool buildMultiFile(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r, const rapidjson::Value*& firstFile)
	{
		std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
		if (extensions.empty())
			return false;

		std::string name = Utils::FileSystem::getFileName(Json::str(rom, "fs_name"));
		std::string romFolder = Json::str(rom, "full_path");
		if (name.empty() || romFolder.empty())
			return false;

		bool hasDescriptor = false;
		for (auto& file : files.GetArray())
		{
			std::string category = Utils::String::toLower(Json::str(file, "category"));
			if (NOT_PLAYABLE.find(category) != NOT_PLAYABLE.cend())
				continue;   // manuals, walkthroughs, patches...

			// Path inside the game folder: <rom folder>/<sub folders>/<file>
			std::string full = Json::str(file, "full_path");
			std::string path = Utils::String::startsWith(full, romFolder + "/") ? full.substr(romFolder.size() + 1) : Json::str(file, "file_name");

			CatalogRecord::Part p;
			p.id = (int)Json::integer(file, "id", 0);
			p.path = path;
			p.size = Json::integer(file, "file_size_bytes", 0);

			if (p.id <= 0 || !safeRelativePath(p.path))
				return false;

			if (firstFile == nullptr)
				firstFile = &file;

			hasDescriptor = hasDescriptor || DESCRIPTOR_EXTENSIONS.count(lowerExtension(p.path)) > 0;
			r.parts.push_back(p);
		}

		if (r.parts.empty())
			return false;

		// A : every file is something the system loads (raw tracks count when a sheet describes them)
		bool discsOnly = true;
		for (auto& p : r.parts)
		{
			std::string ext = lowerExtension(p.path);
			if (ext != ".m3u" && extensions.count(ext) == 0 && !(hasDescriptor && COMPANION_EXTENSIONS.count(ext) > 0))
				discsOnly = false;
		}

		if (discsOnly && extensions.count(".m3u") > 0)
		{
			r.kind = "m3u";
			r.folderName = name;
			r.fileName = name + ".m3u";
			r.discs = playlist(r.parts);
			return !r.discs.empty();
		}

		// B : the game is a folder <name>.<ext>, for systems that use that. The extension is chosen
		// among those the system accepts, so an es_systems without the folder form falls through.
		auto folder = FOLDER_EXTENSIONS.find(r.system);
		if (folder != FOLDER_EXTENSIONS.cend())
		{
			std::string ext;
			for (auto& candidate : folder->second)
			{
				if (extensions.count(candidate) == 0)
					continue;   // not accepted by this ES

				if (lowerExtension(name) == candidate)
				{
					ext = candidate;   // already named so on the server
					break;
				}

				if (ext.empty())
					ext = candidate;
			}

			if (!ext.empty())
			{
				r.kind = "folder";
				r.fileName = lowerExtension(name) == ext ? name : name + ext;
				r.folderName = r.fileName;
				return true;
			}
		}

		// Switch: a game with its update / DLC beside it at the top of its folder. The files carry their
		// title id ("[0100FF500E34A000]"): the base game's ends in 000 (updates 800, DLC others). Exactly
		// one base game: it is the game (its updates and DLC stay in RomM).
		static const std::regex titleId("\\[(0100[0-9A-Fa-f]{12})\\]");
		const CatalogRecord::Part* base = nullptr;
		int bases = 0;

		for (auto& p : r.parts)
		{
			std::smatch m;
			std::string fileName = Utils::FileSystem::getFileName(p.path);
			if (extensions.count(lowerExtension(p.path)) == 0 || !std::regex_search(fileName, m, titleId))
				continue;

			std::string id = Utils::String::toLower(m[1].str());
			if (Utils::String::endsWith(id, "000"))
			{
				base = &p;
				bases++;
			}
		}

		if (bases == 1)
		{
			const CatalogRecord::Part single = *base;
			r.parts.clear();
			r.kind.clear();
			r.fileId = single.id;
			r.fileName = Utils::FileSystem::getFileName(single.path);
			r.size = single.size;

			for (auto& file : files.GetArray())
				if ((int)Json::integer(file, "id", 0) == single.id)
					firstFile = &file;

			return true;
		}

		// C : one sheet the system loads at the top, every other file one of its tracks: the sheet is the
		// game, its tracks beside it in the system folder (as cue + bin games are usually kept)
		const CatalogRecord::Part* sheet = nullptr;
		int sheets = 0;
		bool tracksOnly = true;

		for (auto& p : r.parts)
		{
			std::string ext = lowerExtension(p.path);
			if (DESCRIPTOR_EXTENSIONS.count(ext) > 0 && extensions.count(ext) > 0 && p.path.find('/') == std::string::npos)
			{
				sheet = &p;
				sheets++;
			}
			else if (COMPANION_EXTENSIONS.count(ext) == 0)
				tracksOnly = false;
		}

		if (sheets == 1 && tracksOnly)
		{
			r.kind = "sheet";
			r.fileName = Utils::FileSystem::getFileName(sheet->path);
			r.folderName = Utils::FileSystem::getStem(r.fileName);   // where it is downloaded first

			for (auto& file : files.GetArray())
				if ((int)Json::integer(file, "id", 0) == sheet->id)
					firstFile = &file;

			return true;
		}

		return false;
	}

}   // namespace Romm::Old
