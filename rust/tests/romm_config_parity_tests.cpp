// Compares the rules of the RomM settings, read in Rust, with the C++ code they replaced.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "romm/RommMedia.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	// The tested code only needs the media table from RommMedia.cpp
	std::string getServerCacheDir(const std::string&)
	{
		return "";
	}
}   // namespace Romm

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::RustText::views;
	using Romm::Media;
	using Romm::mediaInfo;

	int failures = 0;
	std::mt19937 generator(20261231);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			std::printf("FAILED %s\n", what.c_str());
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(list.size())];
	}

	// The old rules of RommConfig, kept here as the reference
	bool oldImageMedia(const std::string& image, Media& type)
	{
		for (const auto& m : Romm::allMedia())
		{
			if (m.canBeImage && image == m.key)
			{
				type = m.type;
				return true;
			}
		}
		return false;
	}

	bool oldFetchesFromLibrary(const std::string& image, Media type, const std::set<std::string>& sync)
	{
		Media chosen;
		if (oldImageMedia(image, chosen) && chosen == type)
			return true;

		return !mediaInfo(type).imageOnly && sync.count(mediaInfo(type).key) > 0;
	}

	bool oldFetchesWithRom(const std::string& image, Media type, const std::set<std::string>& sync, const std::set<std::string>& withRom)
	{
		Media chosen;
		if (oldImageMedia(image, chosen) && chosen == type)
			return true;

		if (type == Media::CoverLarge && withRom.count(mediaInfo(Media::Cover).key) > 0)
			return true;

		return !mediaInfo(type).imageOnly && (withRom.count(mediaInfo(type).key) > 0 || sync.count(mediaInfo(type).key) > 0);
	}

	std::string trimmed(std::string part)
	{
		while (!part.empty() && (part.front() == ' ' || part.front() == '\t' || part.front() == '\r' || part.front() == '\n'))
			part.erase(part.begin());
		while (!part.empty() && (part.back() == ' ' || part.back() == '\t' || part.back() == '\r' || part.back() == '\n'))
			part.pop_back();
		return part;
	}

	bool oldHasScope(const std::string& scopes, const std::string& scope)
	{
		if (scopes.empty())
			return false;
		size_t start = 0;
		while (start <= scopes.size())
		{
			const size_t end = scopes.find(',', start);
			const std::string part = scopes.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (!part.empty() && trimmed(part) == scope)
				return true;
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
		return false;
	}

	bool oldIsPaired(const std::string& token, const std::string& pairedUrl, const std::string& baseUrl)
	{
		return !token.empty() && !pairedUrl.empty() && pairedUrl == baseUrl;
	}

	std::string oldServerCacheName(const std::string& baseUrl)
	{
		unsigned long long h = 1469598103934665603ULL;
		for (unsigned char c : baseUrl)
		{
			h ^= c;
			h *= 1099511628211ULL;
		}
		char buffer[17];
		std::snprintf(buffer, sizeof(buffer), "%016llx", h);
		return buffer;
	}

	std::string oldJoinList(const std::set<std::string>& items)
	{
		std::string value;
		for (const auto& item : items)
		{
			if (!value.empty())
				value += ',';
			value += item;
		}
		return value;
	}

	std::set<std::string> oldTrimmedList(const std::string& settings)
	{
		std::set<std::string> names;
		if (settings.empty())
			return names;
		size_t start = 0;
		while (start <= settings.size())
		{
			const size_t end = settings.find(',', start);
			const std::string part = settings.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (!part.empty())
			{
				const std::string name = trimmed(part);
				if (!name.empty())
					names.insert(name);
			}
			if (end == std::string::npos)
				break;
			start = end + 1;
		}
		return names;
	}

	void compareImage()
	{
		std::vector<std::string> images = { "", "auto", "unknown", "COVER", "Cover", "manual" };
		for (const auto& m : Romm::allMedia())
			images.push_back(m.key);
		for (const std::string& image : images)
		{
			Media oldType = Media::Cover;
			const bool oldFound = oldImageMedia(image, oldType);
			const int found = es_romm_image_media(view(image));
			check((found >= 0) == oldFound && (!oldFound || static_cast<Media>(found) == oldType), "the image media " + image);
		}
	}

	std::string randomMediaSet()
	{
		const auto& medias = Romm::allMedia();
		std::string list;
		for (size_t count = below(5); count > 0; --count)
		{
			if (!list.empty())
				list += ',';
			list += medias[below(medias.size())].key;
		}
		return list;
	}

	void compareFetches()
	{
		static const std::vector<std::string> images = { "", "auto", "cover", "screenshot", "manual", "unknown" };
		for (int round = 0; round < 200; ++round)
		{
			const std::string image = images[below(images.size())];
			const auto sync = oldTrimmedList(randomMediaSet());
			const auto withRom = oldTrimmedList(randomMediaSet());
			const auto syncViews = views(sync);
			const auto withRomViews = views(withRom);

			for (size_t index = 0; index < static_cast<size_t>(Media::Count); ++index)
			{
				const Media type = static_cast<Media>(index);
				const bool library = es_romm_fetches_from_library(view(image), static_cast<uint8_t>(type), { syncViews.data(), syncViews.size() });
				check(library == oldFetchesFromLibrary(image, type, sync), "fetches from the library " + mediaInfo(type).key);
				const bool rom = es_romm_fetches_with_rom(view(image), static_cast<uint8_t>(type), { syncViews.data(), syncViews.size() }, { withRomViews.data(), withRomViews.size() });
				check(rom == oldFetchesWithRom(image, type, sync, withRom), "fetches with a rom " + mediaInfo(type).key);
			}
		}
	}

	void compareScopesAndPairing()
	{
		for (int round = 0; round < 500; ++round)
		{
			std::string scopes;
			for (size_t count = below(5); count > 0; --count)
				scopes += pick({ "", " ", "me.read", "assets.write", "tokens", "," }) + (below(2) ? "," : "");
			const std::string scope = pick({ "", " ", "me.read", "assets.write", "token", "assets" });
			check(es_romm_has_scope(view(scopes), view(scope)) == oldHasScope(scopes, scope), "the scope " + scopes);

			const std::string token = below(3) == 0 ? "" : pick({ "tok", "a b", "é" });
			const std::string paired = below(3) == 0 ? "" : pick({ "https://a", "https://b", "https://a/" });
			const std::string base = pick({ "https://a", "https://b", "https://a/" });
			check(es_romm_is_paired(view(token), view(paired), view(base)) == oldIsPaired(token, paired, base), "paired " + token + " " + paired + " " + base);
		}
	}

	void compareNamesAndLists()
	{
		for (int round = 0; round < 500; ++round)
		{
			std::string url;
			for (size_t count = below(4); count > 0; --count)
				url += pick({ "a", "/", "é", " ", ":", "https://romm.local" });
			std::string hash;
			es_romm_server_cache_name(view(url), &hash, append);
			check(hash == oldServerCacheName(url), "the server cache name " + url);

			std::set<std::string> items;
			for (size_t count = below(6); count > 0; --count)
				items.insert(pick({ "a", "b", "cover", "video", "é", " " }));
			const auto itemViews = views(items);
			std::string joined;
			es_romm_join_list({ itemViews.data(), itemViews.size() }, &joined, append);
			check(joined == oldJoinList(items), "the joined list");

			std::string settings;
			for (size_t count = below(15); count > 0; --count)
				settings += pick({ " ", ",", "a", "nes", "é", "snes", "cover" });
			std::set<std::string> names;
			es_romm_trimmed_list(view(settings), &names, [](void* out, const uint8_t* data, size_t length)
			    { static_cast<std::set<std::string>*>(out)->emplace(reinterpret_cast<const char*>(data), length); });
			check(names == oldTrimmedList(settings), "the trimmed list " + settings);
		}
	}

	std::map<std::string, std::string> gValues;
	std::map<std::string, bool> gBools;

	void getSetting(EsText name, void* out, EsAppend callback)
	{
		const auto found = gValues.find(text(name));
		const std::string value = found == gValues.end() ? "" : found->second;
		callback(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	bool getSettingBool(EsText name)
	{
		const auto found = gBools.find(text(name));
		return found != gBools.end() && found->second;
	}

	struct Collected
	{
		std::set<std::string> sync;
		std::set<std::string> withRom;
	};

	void addMedia(void* out, bool withRom, EsText key)
	{
		auto& collected = *static_cast<Collected*>(out);
		(withRom ? collected.withRom : collected.sync).insert(text(key));
	}

	void compareMediaSettings()
	{
		for (int round = 0; round < 200; ++round)
		{
			gValues.clear();
			gBools.clear();

			bool anyMediaSetting = false;
			Collected old;
			for (const auto& m : Romm::allMedia())
			{
				const std::string syncKey = "romm.sync." + m.key;
				const std::string withKey = "romm.withrom." + m.key;

				const bool hasSyncKey = below(4) != 0;
				if (hasSyncKey)
					gValues[syncKey] = "1";
				const bool hasLegacyKey = !m.legacyConf.empty() && below(4) != 0;
				if (hasLegacyKey)
					gValues[m.legacyConf] = "1";

				const bool syncBool = below(2) != 0;
				gBools[syncKey] = syncBool;
				if (!m.legacyConf.empty())
					gBools[m.legacyConf] = below(2) != 0;

				const bool saw = hasSyncKey || hasLegacyKey;
				const bool sync = !hasSyncKey && hasLegacyKey ? gBools[m.legacyConf] : gBools[syncKey];
				if (sync)
					old.sync.insert(m.key);
				anyMediaSetting |= saw;

				if (below(3) == 0)
				{
					gBools[withKey] = true;
					old.withRom.insert(m.key);
				}
			}
			if (!anyMediaSetting)
				old.sync.insert(mediaInfo(Media::Cover).key);

			Collected now;
			const EsRommSettingsHost host = { getSetting, getSettingBool };
			es_romm_config_media(&host, &now, addMedia);
			check(now.sync == old.sync, "the media synced from the library");
			check(now.withRom == old.withRom, "the media fetched with a rom");
		}
	}
}   // namespace

int main()
{
	compareImage();
	compareFetches();
	compareScopesAndPairing();
	compareNamesAndLists();
	compareMediaSettings();
	return failures == 0 ? 0 : 1;
}
