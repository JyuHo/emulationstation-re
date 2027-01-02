// The RomM configuration keeps the upstream formatting: clang-format 19
// rewrites some of its blocks with mixed tabs and spaces.
// clang-format off
#include "romm/RommConfig.h"
#include "romm/RommJson.h"
#include "romm/RommUrl.h"

#include "SystemConf.h"
#include "Paths.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <sstream>
#include <iomanip>
#include <sys/stat.h>
#include <unistd.h>

#ifdef _WIN32
	#include <winsock2.h>   // gethostname
#endif

namespace Romm
{
	void saveHiddenSystems(const std::set<std::string>& systems)
	{
		std::string value;
		for (auto& name : systems)
		{
			if (!value.empty())
				value += ',';

			value += name;
		}

		SystemConf::getInstance()->set(CONF_HIDDEN_SYSTEMS, value);
	}

	void saveSelectedCollections(const std::set<std::string>& keys)
	{
		std::string value;
		for (auto& key : keys)
		{
			if (!value.empty())
				value += ',';

			value += key;
		}

		SystemConf::getInstance()->set(CONF_COLLECTIONS, value);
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
		// FNV-1a 64 bits: stable across runs and builds (std::hash is not guaranteed to be)
		unsigned long long h = 1469598103934665603ULL;
		for (unsigned char c : baseUrl)
		{
			h ^= c;
			h *= 1099511628211ULL;
		}

		std::stringstream ss;
		ss << std::hex << std::setw(16) << std::setfill('0') << h;
		return getCacheRoot() + "/" + ss.str();
	}

	std::string newClientDeviceId()
	{
		std::random_device rd;
		std::mt19937_64 gen(((unsigned long long)rd() << 32) ^ rd() ^ (unsigned long long)std::chrono::steady_clock::now().time_since_epoch().count());

		std::stringstream ss;
		ss << std::hex << std::setfill('0') << std::setw(16) << gen() << std::setw(16) << gen();
		return ss.str();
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
		for (auto& m : allMedia())
		{
			if (m.canBeImage && image == m.key)
			{
				type = m.type;
				return true;
			}
		}

		return false;
	}

	bool RommConfig::fetchesFromLibrary(Media type) const
	{
		Media image;
		if (imageMedia(image) && image == type)
			return true;

		return !mediaInfo(type).imageOnly && syncs(type);
	}

	bool RommConfig::fetchesWithRom(Media type) const
	{
		Media image;
		if (imageMedia(image) && image == type)
			return true;

		// The large cover comes with the rom when the cover does (the library keeps the small one)
		if (type == Media::CoverLarge && withRom(Media::Cover))
			return true;

		// The media synced from the library come too: a game keeps what it showed before its download,
		// whatever the cache holds when it is downloaded
		return !mediaInfo(type).imageOnly && (withRom(type) || syncs(type));
	}

	bool RommConfig::hasScope(const std::string& scope) const
	{
		for (auto& s : Utils::String::split(scopes, ',', true))
			if (Utils::String::trim(s) == scope)
				return true;

		return false;
	}

	bool RommConfig::isPaired() const
	{
		return !token.empty() && !pairedUrl.empty() && pairedUrl == baseUrl();
	}

	RommConfig RommConfig::load()
	{
		RommConfig cfg;

		auto conf = SystemConf::getInstance();
		cfg.enabled = conf->getBool(CONF_ENABLED, false);
		cfg.url = conf->get(CONF_URL);
		cfg.allowSelfSigned = conf->getBool(CONF_INSECURE, false);
		cfg.cacheSize = conf->get(CONF_CACHE_SIZE);
		if (cfg.cacheSize.empty())
			cfg.cacheSize = "auto";

		cfg.image = conf->get(CONF_IMAGE);
		if (cfg.image.empty())
			cfg.image = IMAGE_AUTOMATIC;

		bool anyMediaSetting = false;

		for (auto& m : allMedia())
		{
			// romm.sync.<media>, else the legacy key (romm.covers / romm.manuals / romm.walkthroughs)
			std::string syncKey = std::string(CONF_SYNC_PREFIX) + m.key;
			bool hasSyncKey = !conf->get(syncKey).empty();
			bool hasLegacyKey = m.legacyConf[0] != '\0' && !conf->get(m.legacyConf).empty();
			bool sync = !hasSyncKey && hasLegacyKey ? conf->getBool(m.legacyConf, false) : conf->getBool(syncKey, false);

			if (sync)
				cfg.syncMedia.insert(m.key);

			if (hasSyncKey || hasLegacyKey)
				anyMediaSetting = true;

			if (conf->getBool(std::string(CONF_WITHROM_PREFIX) + m.key, false))
				cfg.withRomMedia.insert(m.key);
		}

		// Before the media settings were exposed, covers were always fetched: keep that default
		// until the user saves the media selection.
		if (!anyMediaSetting)
			cfg.syncMedia.insert(mediaInfo(Media::Cover).key);
		cfg.syncFavorites = conf->getBool(CONF_FAVORITES, false);
		cfg.syncPlaySessions = conf->getBool(CONF_PLAYSESSIONS, false);
		cfg.syncSaves = conf->getBool(CONF_SYNCSAVES, false);

		for (auto& name : Utils::String::split(conf->get(CONF_HIDDEN_SYSTEMS), ','))
		{
			std::string trimmed = Utils::String::trim(name);
			if (!trimmed.empty())
				cfg.hiddenSystems.insert(trimmed);
		}

		for (auto& key : Utils::String::split(conf->get(CONF_COLLECTIONS), ','))
		{
			std::string trimmed = Utils::String::trim(key);
			if (!trimmed.empty())
				cfg.collections.insert(trimmed);
		}

		std::string path = getCredentialsPath();
		if (!Utils::FileSystem::exists(path, false))
			return cfg;

		std::string text = Utils::FileSystem::readAllText(path);

		Utils::Json::Document doc;
		if (!doc.parse(text) || !doc.root().isObject())
		{
			LOG(LogError) << "RomM: unable to parse " << path;
			return cfg;
		}

		cfg.token = Json::str(doc.root(), "token");
		cfg.tokenExpiresAt = Json::str(doc.root(), "token_expires_at");
		cfg.username = Json::str(doc.root(), "username");
		cfg.deviceId = Json::str(doc.root(), "device_id");
		cfg.clientDeviceId = Json::str(doc.root(), "client_device_identifier");
		cfg.pairedUrl = Json::str(doc.root(), "server");
		cfg.scopes = Json::str(doc.root(), "scopes");

		return cfg;
	}

	bool RommConfig::saveCredentials() const
	{
		Utils::FileSystem::createDirectory(getConfigDirectory());

		Utils::Json::Document doc;
		const Utils::Json::Value root = doc.root();
		root.getOrAdd("server").setText(pairedUrl);
		root.getOrAdd("token").setText(token);
		root.getOrAdd("token_expires_at").setText(tokenExpiresAt);
		root.getOrAdd("username").setText(username);
		root.getOrAdd("device_id").setText(deviceId);
		root.getOrAdd("client_device_identifier").setText(clientDeviceId);
		root.getOrAdd("scopes").setText(scopes);

		std::string path = getCredentialsPath();

#ifndef WIN32
		// Create the temporary file with restricted rights before writing the secret into it
		std::string tmp = path + ".tmp";
		FILE* f = fopen(tmp.c_str(), "wb");
		if (f != nullptr)
		{
			fclose(f);
			chmod(tmp.c_str(), S_IRUSR | S_IWUSR);
		}
#endif

		bool ok = writeFileAtomic(path, doc.toString(4));

#ifndef WIN32
		if (ok)
			chmod(path.c_str(), S_IRUSR | S_IWUSR);
#endif
		return ok;
	}

	void RommConfig::clearCredentials(bool keepClientDeviceId)
	{
		RommConfig current = load();

		RommConfig empty;
		if (keepClientDeviceId)
			empty.clientDeviceId = current.clientDeviceId;

		if (empty.clientDeviceId.empty())
			Utils::FileSystem::removeFile(getCredentialsPath());
		else
			empty.saveCredentials();
	}
}

// clang-format on
