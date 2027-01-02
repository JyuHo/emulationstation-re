// The RomM configuration keeps the upstream formatting: clang-format 19
// rewrites some of its blocks with mixed tabs and spaces.
// clang-format off
#include "romm/RommConfig.h"
#include "romm/RommHost.h"
#include "romm/RommUrl.h"

#include "es_rust.h"

#include "SystemConf.h"
#include "Paths.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <unistd.h>

#ifdef _WIN32
	#include <winsock2.h>   // gethostname
#endif

namespace Romm
{
	namespace
	{
		using Utils::RustText::append;
		using Utils::RustText::text;
		using Utils::RustText::view;
		using Utils::RustText::views;

		void saveList(const char* name, const std::set<std::string>& items)
		{
			const auto list = views(items);
			std::string value;
			es_romm_join_list({ list.data(), list.size() }, &value, append);
			SystemConf::getInstance()->set(name, value);
		}

		std::set<std::string> texts(EsTexts list)
		{
			std::set<std::string> items;
			for (size_t i = 0; i < list.count; ++i)
				items.insert(text(list.items[i]));
			return items;
		}
	}   // namespace

	void saveHiddenSystems(const std::set<std::string>& systems)
	{
		saveList(CONF_HIDDEN_SYSTEMS, systems);
	}

	void saveSelectedCollections(const std::set<std::string>& keys)
	{
		saveList(CONF_COLLECTIONS, keys);
	}

	std::string getConfigDirectory()
	{
		return Paths::getConfigPath() + "/romm";
	}

	std::string getCredentialsPath()
	{
		return getConfigDirectory() + "/credentials.json";
	}

	std::string getCacheRoot()
	{
		return Paths::getCachePath() + "/romm";
	}

	std::string getServerCacheDir(const std::string& baseUrl)
	{
		std::string hash;
		es_romm_server_cache_name(view(baseUrl), &hash, append);
		return getCacheRoot() + "/" + hash;
	}

	std::string getDeviceName()
	{
		char hostname[256] = { 0 };
		if (gethostname(hostname, sizeof(hostname) - 1) == 0 && hostname[0] != '\0')
			return hostname;

		return "EmulationStation-RE";
	}

	bool writeFileAtomic(const std::string& path, const std::string& content)
	{
		std::string tmp = path + ".tmp";

		FILE* f = fopen(tmp.c_str(), "wb");
		if (f == nullptr)
		{
			LOG(LogError) << "RomM: unable to write " << tmp;
			return false;
		}

		bool ok = fwrite(content.data(), 1, content.size(), f) == content.size();
		ok = (fflush(f) == 0) && ok;
		fclose(f);

		if (!ok)
		{
			Utils::FileSystem::removeFile(tmp);
			LOG(LogError) << "RomM: unable to write " << tmp << " (disk full ?)";
			return false;
		}

		if (!Utils::FileSystem::renameFile(tmp, path, true))
		{
			Utils::FileSystem::removeFile(tmp);
			LOG(LogError) << "RomM: unable to rename " << tmp << " to " << path;
			return false;
		}

		return true;
	}

	std::string RommConfig::baseUrl() const
	{
		return normalizeUrl(url);
	}

	bool RommConfig::imageMedia(Media& type) const
	{
		const int media = es_romm_image_media(view(image));
		if (media < 0)
			return false;
		type = static_cast<Media>(media);
		return true;
	}

	bool RommConfig::fetchesFromLibrary(Media type) const
	{
		const auto keys = views(syncMedia);
		return es_romm_fetches_from_library(view(image), static_cast<uint8_t>(type), { keys.data(), keys.size() });
	}

	bool RommConfig::fetchesWithRom(Media type) const
	{
		const auto sync = views(syncMedia);
		const auto with = views(withRomMedia);
		return es_romm_fetches_with_rom(view(image), static_cast<uint8_t>(type), { sync.data(), sync.size() }, { with.data(), with.size() });
	}

	bool RommConfig::hasScope(const std::string& scope) const
	{
		return es_romm_has_scope(view(scopes), view(scope));
	}

	bool RommConfig::isPaired() const
	{
		const std::string base = baseUrl();
		return es_romm_is_paired(view(token), view(pairedUrl), view(base));
	}

	EsRommCredentials RommConfig::credentials() const
	{
		return { view(pairedUrl), view(token), view(tokenExpiresAt), view(username), view(deviceId), view(clientDeviceId), view(scopes) };
	}

	void RommConfig::setCredentials(const EsRommCredentials& credentials)
	{
		pairedUrl = text(credentials.server);
		token = text(credentials.token);
		tokenExpiresAt = text(credentials.tokenExpiresAt);
		username = text(credentials.username);
		deviceId = text(credentials.deviceId);
		clientDeviceId = text(credentials.clientDeviceId);
		scopes = text(credentials.scopes);
	}

	RommConfig RommConfig::load()
	{
		RommConfig config;
		es_romm_settings_load(host(), &config, [](void* out, const EsRommSettings* settings) noexcept
		    {
			auto& config = *static_cast<RommConfig*>(out);
			config.enabled = settings->isEnabled;
			config.url = text(settings->url);
			config.allowSelfSigned = settings->allowSelfSigned;
			config.image = text(settings->image);
			config.cacheSize = text(settings->cacheSize);
			config.syncMedia = texts(settings->syncMedia);
			config.withRomMedia = texts(settings->withRomMedia);
			config.syncFavorites = settings->syncFavorites;
			config.syncPlaySessions = settings->syncPlaySessions;
			config.syncSaves = settings->syncSaves;
			config.hiddenSystems = texts(settings->hiddenSystems);
			config.collections = texts(settings->collections);
			config.setCredentials(settings->credentials); });
		return config;
	}

	bool RommConfig::saveCredentials() const
	{
		const EsRommCredentials saved = credentials();
		return es_romm_credentials_save(host(), &saved);
	}

	void RommConfig::clearCredentials(bool keepClientDeviceId)
	{
		es_romm_credentials_clear(host(), keepClientDeviceId);
	}
}

// clang-format on
