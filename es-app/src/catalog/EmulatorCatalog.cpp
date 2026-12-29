// The model of the catalog. Rust reads and writes the documents, and leaves out what could escape its folder or be
// installed without a checksum: rust/es-utils/src/catalog.rs.
#include "catalog/EmulatorCatalog.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

#include <list>
#include <utility>

#ifndef _WIN32
#include <sys/utsname.h>
#endif

namespace catalog
{
	using Utils::RustText::text;
	using Utils::RustText::texts;
	using Utils::RustText::view;
	using Utils::RustText::views;

	bool isSafeId(const std::string& id)
	{
		return es_catalog_is_safe_id(view(id));
	}

	std::string typeName(BuildType type)
	{
		switch (type)
		{
		case BuildType::AppImage: return "appimage";
		case BuildType::Archive: return "archive";
		case BuildType::Flatpak: return "flatpak";
		}
		return "";
	}

	std::string hostArchitecture()
	{
#ifdef _WIN32
		return "windows-x86_64";   // it also runs on ARM
#else
		struct utsname name;
		if (uname(&name) != 0)
			return "";

		std::string arch = name.machine;
		if (arch == "arm64")
			return "aarch64";
		if (arch == "amd64")
			return "x86_64";
		return arch;
#endif
	}

	const Emulator* Catalog::findEmulator(const std::string& id) const
	{
		for (auto& e : emulators)
			if (e.id == id)
				return &e;
		return nullptr;
	}

	const Core* Catalog::findCore(const std::string& id) const
	{
		for (auto& c : cores)
			if (c.id == id)
				return &c;
		return nullptr;
	}

	namespace
	{
		// The catalog or the reason why there is none, as Rust gives them
		struct Reading
		{
			Catalog catalog;
			std::string error;
		};

		void addEmulator(void* out, const EsCatalogEmulator* item) noexcept
		{
			Emulator emulator{ text(item->id), text(item->name), text(item->description), text(item->homepage),
				text(item->license), text(item->logo), texts(item->systems), texts(item->binaries), {} };
			for (size_t i = 0; i < item->builds.count; ++i)
			{
				const EsBuild& build = item->builds.items[i];
				emulator.builds.push_back({ static_cast<BuildType>(build.kind), text(build.url), text(build.version),
				    text(build.sha256), build.size, text(build.program), text(build.portableMark), text(build.reference), text(build.remote) });
			}
			static_cast<Reading*>(out)->catalog.emulators.push_back(std::move(emulator));
		}

		void addCore(void* out, const EsCatalogCore* core) noexcept
		{
			static_cast<Reading*>(out)->catalog.cores.push_back({ text(core->id), text(core->name), text(core->description),
			    texts(core->systems), text(core->url), text(core->version) });
		}

		void setCoreInfo(void* out, EsText url) noexcept
		{
			static_cast<Reading*>(out)->catalog.coreInfoUrl = text(url);
		}

		void setError(void* out, EsText error) noexcept
		{
			static_cast<Reading*>(out)->error = text(error);
		}

		void addInstalled(void* out, const EsInstalledItem* item) noexcept
		{
			auto& installed = *static_cast<Installed*>(out);
			(item->isCore ? installed.cores : installed.emulators)[text(item->id)] = { text(item->kind), text(item->version),
				text(item->path), texts(item->command), text(item->reference) };
		}
	}   // namespace

	std::optional<Catalog> parseCatalog(const std::string& json, const std::string& arch, const std::string& catalogUrl, std::string* error)
	{
		Reading reading;
		const EsCatalogReader reader{ &reading, addEmulator, addCore, setCoreInfo, setError };
		if (es_catalog_read(view(json), view(arch), view(catalogUrl), &reader))
			return std::move(reading.catalog);
		if (error)
			*error = reading.error;
		return std::nullopt;
	}

	const Build* preferredBuild(const Emulator& emulator, bool flatpakAvailable)
	{
		for (auto& b : emulator.builds)
			if (b.type != BuildType::Flatpak || flatpakAvailable)
				return &b;
		return nullptr;
	}

	State emulatorState(const Emulator& emulator, const Installed& installed, bool flatpakAvailable, bool foundInPath)
	{
		auto it = installed.emulators.find(emulator.id);
		if (it == installed.emulators.end())
			return foundInPath ? State::System : State::Available;

		// Flatpak updates its own applications
		if (it->second.type == "flatpak")
			return State::Installed;

		auto build = preferredBuild(emulator, flatpakAvailable);
		if (build && typeName(build->type) == it->second.type && build->version != it->second.version)
			return State::UpdateAvailable;

		return State::Installed;
	}

	State coreState(const Core& core, const Installed& installed, bool foundInSystem)
	{
		auto it = installed.cores.find(core.id);
		if (it == installed.cores.end())
			return foundInSystem ? State::System : State::Available;

		return it->second.version != core.version ? State::UpdateAvailable : State::Installed;
	}

	Installed Installed::parse(const std::string& json)
	{
		Installed installed;
		es_installed_read(view(json), &installed, addInstalled);
		return installed;
	}

	std::string Installed::toJson() const
	{
		std::vector<EsInstalledItem> items;
		std::list<std::vector<EsText>> commands;   // the items point to them
		for (const bool isCore : { false, true })
			for (const auto& [id, item] : isCore ? cores : emulators)
			{
				const std::vector<EsText>& command = commands.emplace_back(views(item.command));
				items.push_back({ isCore, view(id), view(item.type), view(item.version), view(item.path), view(item.ref),
				    { command.data(), command.size() } });
			}

		std::string json;
		es_installed_write({ items.data(), items.size() }, &json, Utils::RustText::append);
		return json;
	}
}
