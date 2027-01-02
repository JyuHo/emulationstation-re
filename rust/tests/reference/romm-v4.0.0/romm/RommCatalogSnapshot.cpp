// Snapshot files of the RomM library: one XML per system, with one <rom> per game. The attributes
// carry the RomM-only data (ids, parts, media URLs and cache files) that must not be copied into
// the user's gamelist.xml; it is plain XML, so the file stays readable.
#include "romm/RommCatalog.h"

#include "Log.h"
#include "romm/RommMediaCache.h"
#include "utils/FileSystemUtil.h"
#include "utils/XmlDocument.h"

#include <string>
#include <vector>

namespace Romm
{
	// Snapshot: one XML file per system, a <rom> per game. RomM-only data are attributes of <rom>,
	// never copied into gamelist.xml.

	static void addText(Utils::Xml::Node& node, const char* name, const std::string& value)
	{
		if (!value.empty())
			node.appendChild(name).setText(value);
	}

	bool writeSnapshotFile(const std::string& path, const std::string& system, const std::vector<CatalogRecord>& records)
	{
		Utils::Xml::Document doc;
		Utils::Xml::Node root = doc.root().appendChild("rommLibrary");
		root.addAttribute("version", "1");
		root.addAttribute("system", system);

		for (auto& r : records)
		{
			Utils::Xml::Node rom = root.appendChild("rom");
			rom.addAttribute("id", std::to_string(r.romId));
			rom.addAttribute("platform", std::to_string(r.platformId));
			rom.addAttribute("fileId", std::to_string(r.fileId));
			rom.addAttribute("file", r.fileName);
			rom.addAttribute("size", std::to_string(r.size));
			rom.addAttribute("updated", r.updatedAt);

			if (r.inPlaylist > 0)
				rom.addAttribute("inPlaylist", std::to_string(r.inPlaylist));

			if (!r.kind.empty())
			{
				rom.addAttribute("kind", r.kind);
				rom.addAttribute("folder", r.folderName);

				for (auto& p : r.parts)
				{
					Utils::Xml::Node part = rom.appendChild("part");
					part.addAttribute("id", std::to_string(p.id));
					part.addAttribute("path", p.path);
					part.addAttribute("size", std::to_string(p.size));
					if (p.romId > 0)
						part.addAttribute("rom", std::to_string(p.romId));
				}

				for (auto& d : r.discs)
					rom.appendChild("disc").addAttribute("path", d);
			}

			// <key>="server path" <key>File="cache file", per media type
			for (auto& m : allMedia())
			{
				size_t i = mediaIndex(m.type);
				if (!r.mediaUrl[i].empty())
					rom.addAttribute(m.key, r.mediaUrl[i]);

				if (!r.mediaFile[i].empty())
					rom.addAttribute(std::string(m.key) + "File", r.mediaFile[i]);

				if (r.mediaSize[i] > 0)
					rom.addAttribute(std::string(m.key) + "Size", std::to_string(r.mediaSize[i]));
			}

			if (r.cheevosId > 0)
				rom.addAttribute("cheevosId", std::to_string(r.cheevosId));

			if (!r.cheevosHash.empty())
				rom.addAttribute("cheevosHash", r.cheevosHash);

			addText(rom, "name", r.name);
			addText(rom, "desc", r.desc);
			addText(rom, "releasedate", r.releaseDate);
			addText(rom, "developer", r.developer);
			addText(rom, "publisher", r.publisher);
			addText(rom, "genre", r.genre);
			addText(rom, "players", r.players);
			addText(rom, "rating", r.rating);
		}

		const bool isSaved = doc.save(path, true);
		if (!isSaved)
			LOG(LogError) << "RomM: unable to write " << path;

		return isSaved;
	}

	bool readSnapshotFile(const std::string& path, std::vector<CatalogRecord>& records)
	{
		Utils::Xml::Document doc;
		std::string error;
		const bool isRead = doc.read(path, error);
		if (!isRead)
		{
			LOG(LogError) << "RomM: unable to parse " << path << " : " << error;
			return false;
		}

		Utils::Xml::Node root = doc.root().child("rommLibrary");
		if (!root)
			return false;

		std::string system = root.attribute("system");

		for (const auto& rom : root.children("rom"))
		{
			CatalogRecord r;
			r.romId = rom.integerAttribute("id");
			r.platformId = rom.integerAttribute("platform");
			r.fileId = rom.integerAttribute("fileId");
			r.size = rom.longAttribute("size");
			r.fileName = rom.attribute("file");
			r.updatedAt = rom.attribute("updated");
			r.kind = rom.attribute("kind");
			r.inPlaylist = rom.integerAttribute("inPlaylist");
			r.folderName = rom.attribute("folder");

			for (const auto& part : rom.children("part"))
			{
				CatalogRecord::Part p;
				p.id = part.integerAttribute("id");
				p.path = part.attribute("path");
				p.size = part.longAttribute("size");
				p.romId = part.integerAttribute("rom");
				r.parts.push_back(p);
			}

			for (const auto& disc : rom.children("disc"))
				r.discs.push_back(disc.attribute("path"));

			for (auto& m : allMedia())
			{
				size_t i = mediaIndex(m.type);
				r.mediaUrl[i] = rom.attribute(m.key);
				r.mediaFile[i] = rom.attribute(std::string(m.key) + "File");
				r.mediaSize[i] = rom.longAttribute(std::string(m.key) + "Size");
			}
			r.cheevosId = rom.integerAttribute("cheevosId");
			r.cheevosHash = rom.attribute("cheevosHash");
			r.system = system;

			r.name = rom.child("name").text();
			r.desc = rom.child("desc").text();
			r.releaseDate = rom.child("releasedate").text();
			r.developer = rom.child("developer").text();
			r.publisher = rom.child("publisher").text();
			r.genre = rom.child("genre").text();
			r.players = rom.child("players").text();
			r.rating = rom.child("rating").text();

			if (r.romId > 0 && !r.fileName.empty())
				records.push_back(r);
		}

		return true;
	}
}   // namespace Romm
