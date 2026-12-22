// Snapshot files of the RomM library: one XML per system, with one <rom> per game. The attributes
// carry the RomM-only data (ids, parts, media URLs and cache files) that must not be copied into
// the user's gamelist.xml; both sides are plain pugixml so the file stays readable.
#include "romm/RommCatalog.h"

#include "Log.h"
#include "romm/RommMediaCache.h"
#include "utils/FileSystemUtil.h"

#include <pugixml.hpp>

#include <string>
#include <vector>

namespace Romm
{
	// Snapshot: one XML file per system, a <rom> per game. RomM-only data are attributes of <rom>,
	// never copied into gamelist.xml.

	static void addText(pugi::xml_node& node, const char* name, const std::string& value)
	{
		if (!value.empty())
			node.append_child(name).text().set(value.c_str());
	}

	bool writeSnapshotFile(const std::string& path, const std::string& system, const std::vector<CatalogRecord>& records)
	{
		pugi::xml_document doc;
		pugi::xml_node root = doc.append_child("rommLibrary");
		root.append_attribute("version").set_value(1);
		root.append_attribute("system").set_value(system.c_str());

		for (auto& r : records)
		{
			pugi::xml_node rom = root.append_child("rom");
			rom.append_attribute("id").set_value(r.romId);
			rom.append_attribute("platform").set_value(r.platformId);
			rom.append_attribute("fileId").set_value(r.fileId);
			rom.append_attribute("file").set_value(r.fileName.c_str());
			rom.append_attribute("size").set_value(std::to_string(r.size).c_str());
			rom.append_attribute("updated").set_value(r.updatedAt.c_str());

			if (r.inPlaylist > 0)
				rom.append_attribute("inPlaylist").set_value(r.inPlaylist);

			if (!r.kind.empty())
			{
				rom.append_attribute("kind").set_value(r.kind.c_str());
				rom.append_attribute("folder").set_value(r.folderName.c_str());

				for (auto& p : r.parts)
				{
					pugi::xml_node part = rom.append_child("part");
					part.append_attribute("id").set_value(p.id);
					part.append_attribute("path").set_value(p.path.c_str());
					part.append_attribute("size").set_value(std::to_string(p.size).c_str());
					if (p.romId > 0)
						part.append_attribute("rom").set_value(p.romId);
				}

				for (auto& d : r.discs)
					rom.append_child("disc").append_attribute("path").set_value(d.c_str());
			}

			// <key>="server path" <key>File="cache file", per media type
			for (auto& m : allMedia())
			{
				size_t i = mediaIndex(m.type);
				if (!r.mediaUrl[i].empty())
					rom.append_attribute(m.key).set_value(r.mediaUrl[i].c_str());

				if (!r.mediaFile[i].empty())
					rom.append_attribute((std::string(m.key) + "File").c_str()).set_value(r.mediaFile[i].c_str());

				if (r.mediaSize[i] > 0)
					rom.append_attribute((std::string(m.key) + "Size").c_str()).set_value(r.mediaSize[i]);
			}

			if (r.cheevosId > 0)
				rom.append_attribute("cheevosId").set_value(r.cheevosId);

			if (!r.cheevosHash.empty())
				rom.append_attribute("cheevosHash").set_value(r.cheevosHash.c_str());

			addText(rom, "name", r.name);
			addText(rom, "desc", r.desc);
			addText(rom, "releasedate", r.releaseDate);
			addText(rom, "developer", r.developer);
			addText(rom, "publisher", r.publisher);
			addText(rom, "genre", r.genre);
			addText(rom, "players", r.players);
			addText(rom, "rating", r.rating);
		}

		std::string tmp = path + ".tmp";
		if (!doc.save_file(tmp.c_str(), "\t", pugi::format_default, pugi::encoding_utf8))
		{
			LOG(LogError) << "RomM: unable to write " << tmp;
			Utils::FileSystem::removeFile(tmp);
			return false;
		}

		if (!Utils::FileSystem::renameFile(tmp, path, true))
		{
			LOG(LogError) << "RomM: unable to rename " << tmp;
			Utils::FileSystem::removeFile(tmp);
			return false;
		}

		return true;
	}

	bool readSnapshotFile(const std::string& path, std::vector<CatalogRecord>& records)
	{
		pugi::xml_document doc;
		pugi::xml_parse_result res = doc.load_file(path.c_str());
		if (!res)
		{
			LOG(LogError) << "RomM: unable to parse " << path << " : " << res.description();
			return false;
		}

		pugi::xml_node root = doc.child("rommLibrary");
		if (!root)
			return false;

		std::string system = root.attribute("system").as_string();

		for (pugi::xml_node rom = root.child("rom"); rom; rom = rom.next_sibling("rom"))
		{
			CatalogRecord r;
			r.romId = rom.attribute("id").as_int();
			r.platformId = rom.attribute("platform").as_int();
			r.fileId = rom.attribute("fileId").as_int();
			r.size = rom.attribute("size").as_llong();
			r.fileName = rom.attribute("file").as_string();
			r.updatedAt = rom.attribute("updated").as_string();
			r.kind = rom.attribute("kind").as_string();
			r.inPlaylist = rom.attribute("inPlaylist").as_int();
			r.folderName = rom.attribute("folder").as_string();

			for (pugi::xml_node part = rom.child("part"); part; part = part.next_sibling("part"))
			{
				CatalogRecord::Part p;
				p.id = part.attribute("id").as_int();
				p.path = part.attribute("path").as_string();
				p.size = part.attribute("size").as_llong();
				p.romId = part.attribute("rom").as_int();
				r.parts.push_back(p);
			}

			for (pugi::xml_node disc = rom.child("disc"); disc; disc = disc.next_sibling("disc"))
				r.discs.push_back(disc.attribute("path").as_string());

			for (auto& m : allMedia())
			{
				size_t i = mediaIndex(m.type);
				r.mediaUrl[i] = rom.attribute(m.key).as_string();
				r.mediaFile[i] = rom.attribute((std::string(m.key) + "File").c_str()).as_string();
				r.mediaSize[i] = rom.attribute((std::string(m.key) + "Size").c_str()).as_llong();
			}
			r.cheevosId = rom.attribute("cheevosId").as_int();
			r.cheevosHash = rom.attribute("cheevosHash").as_string();
			r.system = system;

			r.name = rom.child("name").text().as_string();
			r.desc = rom.child("desc").text().as_string();
			r.releaseDate = rom.child("releasedate").text().as_string();
			r.developer = rom.child("developer").text().as_string();
			r.publisher = rom.child("publisher").text().as_string();
			r.genre = rom.child("genre").text().as_string();
			r.players = rom.child("players").text().as_string();
			r.rating = rom.child("rating").text().as_string();

			if (r.romId > 0 && !r.fileName.empty())
				records.push_back(r);
		}

		return true;
	}
}   // namespace Romm
