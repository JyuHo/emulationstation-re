// The model of the catalog. Rust reads and writes the documents, and leaves out what could escape its folder or be
// installed without a checksum: rust/es-utils/src/catalog.rs.
#include "catalog/EmulatorCatalog.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

#include <list>
#include <utility>
#include <vector>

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
		return text(es_catalog_type_name(static_cast<int32_t>(type)));
	}

	std::string hostArchitecture()
	{
#ifdef _WIN32
		return "windows-x86_64";   // it also runs on ARM
#else
		struct utsname name;
		if (uname(&name) != 0)
			return "";

		std::string arch;
		es_catalog_architecture(view(name.machine), &arch, Utils::RustText::append);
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

	namespace
	{
		// The builds, as Rust reads them. The texts point into the strings of the emulator, which outlive the calls:
		// the same layout as EsBuild, so no copy of the texts is made.
		struct EsBuildsHolder
		{
			std::vector<EsBuild> items;

			explicit EsBuildsHolder(const Emulator& emulator)
			{
				items.reserve(emulator.builds.size());
				for (const Build& build : emulator.builds)
					items.push_back({ static_cast<EsBuildKind>(static_cast<int>(build.type)), Utils::RustText::view(build.url), Utils::RustText::view(build.version), Utils::RustText::view(build.sha256),
					    build.size, Utils::RustText::view(build.exec), Utils::RustText::view(build.portableMark), Utils::RustText::view(build.ref), Utils::RustText::view(build.remote) });
			}

			EsBuilds all() const
			{
				return { items.data(), items.size() };
			}
		};

		// The states have the same order in the C++ enumeration and in Rust.
		State stateOf(EsCatalogState state)
		{
			return static_cast<State>(static_cast<int>(state));
		}
	}   // namespace

	const Build* preferredBuild(const Emulator& emulator, bool flatpakAvailable)
	{
		const EsBuildsHolder builds(emulator);
		const int32_t index = es_catalog_preferred_build(builds.all(), flatpakAvailable);
		return index >= 0 && static_cast<size_t>(index) < emulator.builds.size() ? &emulator.builds[index] : nullptr;
	}

	State emulatorState(const Emulator& emulator, const Installed& installed, bool flatpakAvailable, bool foundInPath)
	{
		const auto it = installed.emulators.find(emulator.id);
		const bool hasInstalled = it != installed.emulators.end();
		const std::string type = hasInstalled ? it->second.type : "";
		const std::string version = hasInstalled ? it->second.version : "";
		const EsBuildsHolder builds(emulator);
		return stateOf(es_catalog_emulator_state(builds.all(), hasInstalled, view(type), view(version), flatpakAvailable, foundInPath));
	}

	State coreState(const Core& core, const Installed& installed, bool foundInSystem)
	{
		const auto it = installed.cores.find(core.id);
		const bool hasInstalled = it != installed.cores.end();
		const std::string version = hasInstalled ? it->second.version : "";
		return stateOf(es_catalog_core_state(hasInstalled, view(version), view(core.version), foundInSystem));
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
