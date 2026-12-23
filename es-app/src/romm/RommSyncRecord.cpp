#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommSync.h"

#include "HttpReq.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Turning a RomM rom into a snapshot record
	//
	// toRecord is the single place where the server JSON becomes what ES reads later: the file to
	// launch, the metadata shown in the lists, the achievements identifiers, and the media names in
	// the cache. It runs on the fetch workers, so it only reads its arguments and the mapping.
	// ---------------------------------------------------------------------------------------------

	// RomM file categories that come with a game but are not a version of it (as in Grout)
	const std::set<std::string> NOT_PLAYABLE = { "manual", "walkthrough", "soundtrack", "screenshot", "cheat", "patch", "update", "dlc" };   // NOLINT(bugprone-throwing-static-initialization): fixed table

	// One RomM rom as a snapshot record. False: not shown (unmapped platform, unsupported multi-file game...).
	bool toRecord(const Utils::Json::Value& rom, const std::map<int, std::string>& mapping, CatalogRecord& r, long long& updatedEpoch,
	    const StoredMedia* stored)
	{
		r.romId = Json::smallInteger(rom, "id", 0);
		r.platformId = Json::smallInteger(rom, "platform_id", 0);
		r.updatedAt = Json::str(rom, "updated_at");
		updatedEpoch = parseIsoUtc(r.updatedAt);

		if (r.romId <= 0)
			return false;

		auto system = mapping.find(r.platformId);
		if (system == mapping.cend())
			return false;

		r.system = system->second;

		if (Json::boolean(rom, "missing_from_fs", false) || !Json::boolean(rom, "has_file_on_disk", true))
			return false;

		const Utils::Json::Value fileList = rom["files"];
		if (!fileList.isArray() || fileList.size() == 0)
			return false;

		const std::vector<Utils::Json::Value> files = fileList.children();
		Utils::Json::Value chosen;
		bool psn = false;

#ifdef BATOCERA
		psn = r.system == "ps3" && buildPsn(rom, fileList, r, chosen);
#endif

		// Multi-file games: a playlist, a folder game or a sheet with its tracks (A / B / C), else not shown
		if (!psn && Json::boolean(rom, "has_multiple_files", false))
		{
			if (!buildMultiFile(rom, fileList, r, chosen) || !chosen.exists())
			{
				LOG(LogInfo) << "RomM: " << Json::str(rom, "fs_name") << " (" << r.system << "): multi-file game this system cannot show, skipped";
				return false;
			}
		}

		// The file a player would launch: the first one not categorized as an extra. Multi-file
		// games have already chosen their entry above; this is the single-file case and fallback.
		for (const Utils::Json::Value& file : files)
		{
			if (chosen.exists())
				break;

			std::string category = Utils::String::toLower(Json::str(file, "category"));
			if (NOT_PLAYABLE.find(category) == NOT_PLAYABLE.cend())
			{
				chosen = file;
				break;
			}
		}

		if (!chosen.exists())
			chosen = files.front();

		r.fileId = Json::smallInteger(chosen, "id", 0);

		// RetroAchievements (RomM computes the hash with RAHasher, as rcheevos does in ES).
		// ES stores the hash uppercase (FileData::checkCheevosHash); the file's hash wins over the
		// rom-level one when both are present.
		long long raId = Json::integer(rom, "ra_id", 0);
		r.cheevosId = raId > 0 ? (int)raId : 0;

		std::string raHash = Json::str(chosen, "ra_hash");
		if (raHash.empty())
			raHash = Json::str(rom, "ra_hash");

		r.cheevosHash = Utils::String::toUpper(raHash);

		if (r.kind.empty())
		{
			r.fileName = Utils::FileSystem::getFileName(Json::str(chosen, "file_name"));
			r.size = Json::integer(chosen, "file_size_bytes", Json::integer(rom, "fs_size_bytes", 0));
		}
		else
		{
			// Multi-file games: their files. A disc game with add-ons: its image, then the add-ons.
			r.size = r.kind == "ps3addons" ? Json::integer(chosen, "file_size_bytes", 0) : 0;
			for (auto& p : r.parts)
				r.size += p.size;
		}

		if (r.fileId <= 0 || r.fileName.empty())
			return false;

#ifdef BATOCERA
		if (r.system == "switch" && r.kind.empty())
			addSwitchAddons(fileList, r);
#endif

		r.name = Json::str(rom, "name");
		if (r.name.empty())
			r.name = Json::str(rom, "fs_name_no_ext");

		r.desc = Json::str(rom, "summary");

		const Utils::Json::Value md = rom["metadatum"];
		if (md.isObject())
		{
			r.genre = Json::join(md, "genres");
			r.developer = Json::join(md, "developers");
			r.publisher = Json::join(md, "publishers");

			if (r.developer.empty())
				r.developer = Json::first(md, "companies");

			r.players = Json::str(md, "player_count");
			r.releaseDate = formatEsDate(Json::integer(md, "first_release_date", 0));

			double rating = Json::number(md, "average_rating", -1);
			if (rating > 0)
			{
				// RomM ratings are 0-100 (IGDB scale), ES uses 0-1
				rating = std::min(1.0, std::max(0.0, rating / 100.0));
				char buf[16];
				snprintf(buf, sizeof(buf), "%.2f", rating);
				r.rating = buf;
			}
		}

		// Documents (ES shows PDF manuals, PDF/image maps). Uploaded ones are files of the rom
		// (categories manual / walkthrough), downloaded by id through the content endpoint. A
		// document the user chose in RomM wins over the scraped one: setResource keeps the first.
		auto isPdf = [](const std::string& name)
		{ return Utils::String::toLower(Utils::FileSystem::getExtension(name.substr(0, name.find('?')))) == ".pdf"; };
		auto documentUrl = [&r](const Utils::Json::Value& file)
		{
			return "/api/roms/" + std::to_string(r.romId) + "/content/" + HttpReq::urlEncode(Json::str(file, "file_name")) +
			    "?file_ids=" + std::to_string(Json::integer(file, "id", 0));
		};

		for (const Utils::Json::Value& file : files)
		{
			std::string category = Utils::String::toLower(Json::str(file, "category"));
			std::string name = Json::str(file, "file_name");
			if (!isPdf(name) || Json::integer(file, "id", 0) <= 0)
				continue;

			const size_t iManual = mediaIndex(Media::Manual), iWalk = mediaIndex(Media::Walkthrough);

			if (category == "manual" && r.mediaUrl[iManual].empty())   // the manual chosen by the user wins over the scraped one
			{
				r.mediaUrl[iManual] = documentUrl(file);
				r.mediaFile[iManual] = std::to_string(r.romId) + ".pdf";
			}
			else if (category == "walkthrough" && r.mediaUrl[iWalk].empty())
			{
				r.mediaUrl[iWalk] = documentUrl(file);
				r.mediaFile[iWalk] = std::to_string(r.romId) + ".pdf";
			}
		}

		// Static resources of RomM (/assets/romm/resources/...): file named <rom id><extension> in
		// the cache. setResource is first-wins, so the calls below go from most to least specific.
		// With the media RomM stores (stored), a path missing from the server's disk is skipped, so
		// the next candidate fills the slot instead of a download that would fail with a 404.
		auto setResource = [&r, stored](Media type, const std::string& url, const std::string& defaultExt)
		{
			size_t i = mediaIndex(type);
			if (!r.mediaUrl[i].empty() || coverPath(url).empty())
				return;

			long long size = 0;
			if (stored != nullptr)
			{
				auto file = stored->find(resourceKey(url));
				if (file == stored->cend())
					return;

				size = file->second;
			}

			r.mediaUrl[i] = url;
			r.mediaFile[i] = std::to_string(r.romId) + mediaExtension(url, defaultExt);
			r.mediaSize[i] = size;
		};

		std::string manual = Json::str(rom, "path_manual");
		if (isPdf(manual))
			setResource(Media::Manual, manual, ".pdf");

		setResource(Media::Cover, Json::str(rom, "path_cover_small"), ".png");

		// ScreenScraper media stored by RomM (when it scraped them), marquee also from an imported gamelist
		const Utils::Json::Value ss = rom["ss_metadata"];
		const Utils::Json::Value gamelist = rom["gamelist_metadata"];

		setResource(Media::Marquee, Json::str(ss, "marquee_path"), ".png");
		setResource(Media::Bezel, Json::str(ss, "bezel_path"), ".png");
		setResource(Media::Marquee, Json::str(gamelist, "marquee_path"), ".png");

		// More ScreenScraper media, else those of an imported gamelist (setResource keeps the first found)
		const struct
		{
			Media type;
			const char* field;
		} more[] = {
			{ Media::Box, "box2d_path" },
			{ Media::BoxBack, "box2d_back_path" },
			{ Media::Box3d, "box3d_path" },
			{ Media::FanArt, "fanart_path" },
			{ Media::TitleShot, "title_screen_path" },
			{ Media::Wheel, "logo_path" },
			{ Media::Mix, "miximage_path" },
			{ Media::MixV2, "miximage_v2_path" },
			{ Media::Cartridge, "physical_path" },
			{ Media::BoxSide, "box2d_side_path" },
		};

		for (auto& item : more)
		{
			setResource(item.type, Json::str(ss, item.field), ".png");
			setResource(item.type, Json::str(gamelist, item.field), ".png");
		}

		// RomM already picks the video among its sources (ScreenScraper, gamelist, LaunchBox); else
		// the ScreenScraper normalized one. coverPath rejects external URLs, so only a resource path
		// is cached; a link stays a link the user can open elsewhere.
		setResource(Media::Video, Json::str(rom, "path_video"), ".mp4");
		setResource(Media::Video, Json::str(ss, "video_normalized_path"), ".mp4");

		// Only as the image shown: the large cover, the first screenshot. They do not replace a cover
		// in the lists; setResource only fills an empty slot.
		setResource(Media::CoverLarge, Json::str(rom, "path_cover_large"), ".png");
		const std::string screenshot = Json::first(rom, "merged_screenshots");
		setResource(Media::Screenshot, screenshot, ".png");

		// No cover: the image ES presents comes from the large cover, a screenshot, the title screen,
		// the mix image or the box front, whichever exists first (setResource keeps the first found)
		setResource(Media::Cover, Json::str(rom, "path_cover_large"), ".png");

		setResource(Media::Cover, screenshot, ".png");

		for (auto field : { "title_screen_path", "miximage_path", "miximage_v2_path", "box2d_path" })
		{
			setResource(Media::Cover, Json::str(ss, field), ".png");
			setResource(Media::Cover, Json::str(gamelist, field), ".png");
		}

		return true;
	}

}   // namespace Romm
