#include "romm/RommCatalog.h"

#include "GamesFolder.h"
#include "es_rust_romm_catalog.h"
#include "romm/RommConfig.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"
#include "utils/XmlNode.h"

#include <deque>
#include <string>
#include <vector>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::string getLibraryDir(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/library";
	}

	long long getRemoteSize(const std::string& path)
	{
		return es_romm_catalog_remote_size(view(path));
	}

	void RommCatalog::prepare(const Utils::Xml::Node& systemList)
	{
		std::deque<std::string> texts;   // the systems point to them
		const auto keep = [&texts](const std::string& value)
		{ return view(texts.emplace_back(value)); };

		std::vector<EsRommSystem> systems;
		for (const auto& system : systemList.children("system"))
			systems.push_back({ keep(system.child("name").text()), keep(system.child("fullname").text()),
			    keep(GamesFolder::ofSystem(system.child("path").text())), keep(system.child("extension").text()) });
		es_romm_catalog_prepare(host(), { systems.data(), systems.size() });
	}

	bool RommCatalog::isActive()
	{
		return es_romm_catalog_active();
	}

	bool RommCatalog::hasGamesFor(const std::string& systemName)
	{
		return es_romm_catalog_has_games(view(systemName));
	}

	int RommCatalog::getRomId(const std::string& path)
	{
		return es_romm_catalog_rom_id(view(path));
	}

	std::string RommCatalog::getSystemFullName(const std::string& systemName)
	{
		std::string name;
		es_romm_catalog_system_full_name(view(systemName), &name, append);
		return name;
	}
}   // namespace Romm
