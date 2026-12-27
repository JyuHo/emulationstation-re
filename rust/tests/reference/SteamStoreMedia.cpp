// The C++ code that es-utils/src/steam*.rs replaced.
// Media of the Steam scraper: the answer holds file names, which are checked before they become part
// of an address on Steam's picture and video hosts.
#include "SteamStoreInternal.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

using namespace OldSteamStoreDetail;
using rapidjson::Value;

namespace
{
	const std::string ASSETS_URL = "https://shared.akamai.steamstatic.com/store_item_assets/";
	const std::string TRAILERS_URL = "https://video.akamai.steamstatic.com/store_trailers/";

	std::string safePath(const std::string& path)
	{
		const bool valid = !path.empty() && path[0] != '/' && path.find("..") == std::string::npos &&
		    std::all_of(path.cbegin(), path.cend(), [](unsigned char c)
		        { return std::isalnum(c) || std::string("_-./?=&%").find(static_cast<char>(c)) != std::string::npos; });

		return valid ? path : std::string();
	}

	void readAssets(const Value& item, OldSteamStore::Game& game)
	{
		const Value& assets = member(item, "assets");
		const std::string format = text(assets, "asset_url_format");
		const std::string placeholder = "${FILENAME}";
		const auto position = format.find(placeholder);

		auto url = [&](std::initializer_list<const char*> fields) -> std::string
		{
			for (const char* field : fields)
			{
				const std::string file = text(assets, field);
				if (file.empty() || position == std::string::npos)
					continue;

				const std::string path = safePath(std::string(format).replace(position, placeholder.size(), file));
				if (!path.empty())
					return ASSETS_URL + path;
			}

			return "";
		};

		game.box = url({ "library_capsule_2x", "library_capsule" });
		game.fanart = url({ "library_hero", "library_hero_2x" });   // 1920 pixels wide, the other one 3840

		// The answer does not name the logo. Its address is fixed, and a missing one is only skipped.
		game.logo = ASSETS_URL + "steam/apps/" + std::to_string(game.appId) + "/logo.png";

		if (const Value* shot = firstOf(member(member(item, "screenshots"), "all_ages_screenshots")))
		{
			// "ss_<hash>.jpg?t=..." is the original; this suffix asks for the full HD version
			std::string path = safePath(text(*shot, "filename"));
			const auto extension = path.find(".jpg");
			if (extension != std::string::npos)
				game.screenshot = ASSETS_URL + path.insert(extension, ".1920x1080");
		}
	}

	std::string microTrailer(const Value& trailers)
	{
		const Value* trailer = firstOf(member(trailers, "highlights"));
		if (trailer == nullptr)
			return "";

		const Value& clips = member(*trailer, "microtrailer");
		if (clips.IsArray())
		{
			for (const auto& clip : clips.GetArray())
			{
				const std::string path = safePath(text(clip, "filename"));
				if (!path.empty() && text(clip, "type") == "video/mp4")
					return TRAILERS_URL + path;
			}
		}

		return "";
	}
}   // namespace

void OldSteamStoreDetail::readMedia(const Value& item, OldSteamStore::Game& game)
{
	readAssets(item, game);
	game.video = microTrailer(member(item, "trailers"));
}
