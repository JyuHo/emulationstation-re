// The code that RommSyncPackages.cpp had before its JSON was read in Rust. Used by the parity tests only.
#include "reference/RommRecord.h"

#include "romm/RommCatalog.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"


#include <regex>
#include <set>
#include <string>
#include <vector>

namespace Romm::Old
{
	// ---------------------------------------------------------------------------------------------
	// Batocera packages: PS3 (pkg/rap) and Switch (nsp/nsz) games
	//
	// These systems install files beside the rom, so the record describes what the downloader must
	// fetch and what the launcher will see. The classification comes from RomM's file list and
	// categories; the install scripts themselves are outside the sync.
	// ---------------------------------------------------------------------------------------------
#ifdef BATOCERA
	// A package that is not a base game, by its name
	static bool isAddonPackage(const std::string& name)
	{
		std::string n = Utils::String::toLower(name);
		for (auto tag : { "(dlc)", "(update", "(patch", "(unlock key)", "add-on", "addon" })
			if (n.find(tag) != std::string::npos)
				return true;

		return false;
	}

	// PS3 games with .pkg installers and licenses (.rap, .edat), whatever their RomM category:
	//  - a disc image the system launches (.iso) at the top: the game (kind "ps3addons"); the packages
	//    (updates, DLC) and licenses are installed into RPCS3 after its download;
	//  - else a PSN game (kind "psn"): base game, a .pkg at the top. ES shows <name>.psn, which
	//    batocera-romm-ps3-install writes once it has installed the packages into RPCS3.
	// The returned baseFile is the file whose URL and name the downloader uses for the entry.
	bool buildPsn(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r, const rapidjson::Value*& baseFile)
	{
		std::string romFolder = Json::str(rom, "full_path");
		std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
		const rapidjson::Value* base = nullptr;
		const rapidjson::Value* firstTopPkg = nullptr;
		const rapidjson::Value* disc = nullptr;
		std::vector<CatalogRecord::Part> parts;
		long long size = 0;

		for (auto& file : files.GetArray())
		{
			std::string name = Json::str(file, "file_name");
			std::string ext = lowerExtension(name);
			std::string full = Json::str(file, "full_path");
			bool top = romFolder.empty() || !Utils::String::startsWith(full, romFolder + "/") || full.find('/', romFolder.size() + 1) == std::string::npos;

			if (ext != ".pkg" && ext != ".rap" && ext != ".edat")
			{
				if (top && disc == nullptr && ext != ".psn" && extensions.count(ext) > 0)
					disc = &file;

				continue;
			}

			CatalogRecord::Part p;
			p.id = (int)Json::integer(file, "id", 0);
			p.path = !romFolder.empty() && Utils::String::startsWith(full, romFolder + "/") ? full.substr(romFolder.size() + 1) : name;
			p.size = Json::integer(file, "file_size_bytes", 0);

			if (p.id <= 0 || !safeRelativePath(p.path))
				return false;

			if (ext == ".pkg" && p.path.find('/') == std::string::npos)
			{
				if (firstTopPkg == nullptr)
					firstTopPkg = &file;

				if (base == nullptr && !isAddonPackage(name))
					base = &file;
			}

			parts.push_back(p);
			size += p.size;
		}

		if (parts.empty())
			return false;

		if (disc != nullptr)
		{
			r.kind = "ps3addons";
			r.parts = parts;
			r.fileName = Utils::FileSystem::getFileName(Json::str(*disc, "file_name"));
			r.size = Json::integer(*disc, "file_size_bytes", 0) + size;
			baseFile = disc;
			return true;
		}

		if (base == nullptr)
			base = firstTopPkg;   // only packages named as add-ons at the top: the first one

		if (base == nullptr)
			return false;

		std::string name = Utils::FileSystem::getFileName(Json::str(rom, "fs_name"));
		if (lowerExtension(name) == ".pkg")
			name = name.substr(0, name.size() - 4);

		if (name.empty())
			return false;

		r.kind = "psn";
		r.parts = parts;
		r.fileName = name + ".psn";
		r.size = size;
		baseFile = base;
		return true;
	}
#endif

#ifdef BATOCERA
	// Switch: the game's updates and DLC (.nsp, .nsz), downloaded with it into switch_update/update/
	// and switch_update/dlc/. By RomM category, else by title id (...800: update, ...000: a base game).
	// The parts are ordered as the install expects them: base game, then updates, then DLC.
	void addSwitchAddons(const rapidjson::Value& files, CatalogRecord& r)
	{
		static const std::regex titleId("\\[(0100[0-9A-Fa-f]{12})\\]");

		for (auto& file : files.GetArray())
		{
			int id = (int)Json::integer(file, "id", 0);
			std::string name = Utils::FileSystem::getFileName(Json::str(file, "file_name"));
			std::string ext = lowerExtension(name);
			if (id <= 0 || id == r.fileId || (ext != ".nsp" && ext != ".nsz") || !safeRelativePath(name))
				continue;

			std::string folder = Utils::String::toLower(Json::str(file, "category"));
			if (folder != "update" && folder != "dlc")
			{
				std::smatch m;
				if (!std::regex_search(name, m, titleId))
					continue;

				std::string tid = Utils::String::toLower(m[1].str());
				if (Utils::String::endsWith(tid, "000"))
					continue;

				folder = Utils::String::endsWith(tid, "800") ? "update" : "dlc";
			}

			CatalogRecord::Part p;
			p.id = id;
			p.path = folder + "/" + name;
			p.size = Json::integer(file, "file_size_bytes", 0);
			r.parts.push_back(p);
			r.size += p.size;
		}

		if (!r.parts.empty())
			r.kind = "switchaddons";
	}
#endif

}   // namespace Romm::Old
