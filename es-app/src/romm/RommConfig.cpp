// The RomM configuration keeps the upstream formatting: clang-format 19
// rewrites some of its blocks with mixed tabs and spaces.
// clang-format off
#include "romm/RommConfig.h"
#include "romm/RommJson.h"
#include "romm/RommUrl.h"

#include "es_rust.h"

#include "SystemConf.h"
#include "Paths.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/RustTexts.h"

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

		void getSetting(EsText name, void* out, EsAppend cb) noexcept
		{
			const std::string value = SystemConf::getInstance()->get(text(name));
			cb(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
		}

		bool getSettingBool(EsText name) noexcept
		{
			return SystemConf::getInstance()->getBool(text(name), false);
		}

		void addMedia(void* out, bool withRom, EsText key) noexcept
		{
			auto& config = *static_cast<RommConfig*>(out);
			(withRom ? config.withRomMedia : config.syncMedia).insert(text(key));
		}

		void addName(void* out, const uint8_t* data, size_t length) noexcept
		{
			static_cast<std::set<std::string>*>(out)->emplace(reinterpret_cast<const char*>(data), length);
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

		const EsRommSettingsHost host = { getSetting, getSettingBool };
		es_romm_config_media(&host, &cfg, addMedia);
		cfg.syncFavorites = conf->getBool(CONF_FAVORITES, false);
		cfg.syncPlaySessions = conf->getBool(CONF_PLAYSESSIONS, false);
		cfg.syncSaves = conf->getBool(CONF_SYNCSAVES, false);

		const std::string hiddenSystems = conf->get(CONF_HIDDEN_SYSTEMS);
		es_romm_trimmed_list(view(hiddenSystems), &cfg.hiddenSystems, addName);

		const std::string collections = conf->get(CONF_COLLECTIONS);
		es_romm_trimmed_list(view(collections), &cfg.collections, addName);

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
