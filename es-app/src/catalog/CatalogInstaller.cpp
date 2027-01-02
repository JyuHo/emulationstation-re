// The installer is in Rust: rust/es-utils/src/catalog_installer
#include "catalog/CatalogInstaller.h"

#include "Paths.h"
#include "catalog/CatalogHost.h"
#include "catalog/CatalogReading.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <vector>

using namespace catalog;
using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	CatalogInstaller::Result work(EsCatalogWork what, const std::string& id, const CatalogInstaller::Progress& progress)
	{
		const auto report = [](void* out, const uint8_t* data, size_t length) noexcept
		{
			if (const auto& show = *static_cast<const CatalogInstaller::Progress*>(out); show)
				show(Utils::RustText::text({ data, length }));
		};
		std::string error;
		if (es_catalog_work(CatalogHost::get(), what, view(id), const_cast<CatalogInstaller::Progress*>(&progress), report, &error, append))
			return { "OK", 0 };
		return { error, 1 };
	}
}   // namespace

std::optional<Catalog> CatalogInstaller::fetchCatalog(std::string* error)
{
	CatalogReading reading;
	const EsCatalogReader reader = reading.reader();
	if (es_catalog_fetch(CatalogHost::get(), &reader))
		return std::move(reading.catalog);
	if (error != nullptr)
		*error = reading.error;
	return std::nullopt;
}

Installed CatalogInstaller::loadInstalled()
{
	const auto add = [](void* out, const EsInstalledItem* item) noexcept
	{
		using Utils::RustText::text;
		auto& installed = *static_cast<Installed*>(out);
		(item->isCore ? installed.cores : installed.emulators)[text(item->id)] = { text(item->kind), text(item->version),
			text(item->path), Utils::RustText::texts(item->command), text(item->reference) };
	};
	Installed installed;
	es_catalog_installed(CatalogHost::get(), &installed, add);
	return installed;
}

void CatalogInstaller::followMovedFolder()
{
	es_catalog_follow_moved_folder(CatalogHost::get());
}

bool CatalogInstaller::isFlatpakAvailable()
{
	return es_catalog_has_flatpak(CatalogHost::get());
}

State CatalogInstaller::state(const Emulator& emulator, const Installed& installed)
{
	const auto it = installed.emulators.find(emulator.id);
	const InstalledItem item = it != installed.emulators.cend() ? it->second : InstalledItem{};
	const std::vector<EsBuild> builds = viewsOf(emulator.builds);
	const std::vector<EsText> binaries = Utils::RustText::views(emulator.binaries);
	return static_cast<State>(es_catalog_emulator_state(CatalogHost::get(), { builds.data(), builds.size() }, { binaries.data(), binaries.size() },
	    it != installed.emulators.cend(), view(item.type), view(item.version)));
}

State CatalogInstaller::state(const Core& core, const Installed& installed)
{
	const auto it = installed.cores.find(core.id);
	const std::string version = it != installed.cores.cend() ? it->second.version : "";
	return static_cast<State>(es_catalog_core_state(CatalogHost::get(), view(core.id), view(core.version), it != installed.cores.cend(), view(version)));
}

CatalogInstaller::Result CatalogInstaller::installEmulator(const std::string& id, const Progress& progress)
{
	return work(EsCatalogWork::InstallEmulator, id, progress);
}

bool CatalogInstaller::hasOwnFiles(const std::string& id)
{
	return es_catalog_has_own_files(CatalogHost::get(), view(id));
}

CatalogInstaller::Result CatalogInstaller::uninstallEmulator(const std::string& id, bool keepsOwnFiles, const Progress& progress)
{
	return work(keepsOwnFiles ? EsCatalogWork::UninstallEmulator : EsCatalogWork::EraseEmulator, id, progress);
}

bool CatalogInstaller::lacksVisualCpp(const std::string& id)
{
	return es_catalog_lacks_visual_cpp(CatalogHost::get(), view(id));
}

CatalogInstaller::Result CatalogInstaller::installVisualCpp(const Progress& progress)
{
	return work(EsCatalogWork::InstallVisualCpp, "", progress);
}

CatalogInstaller::Result CatalogInstaller::installCore(const std::string& id, const Progress& progress)
{
	return work(EsCatalogWork::InstallCore, id, progress);
}

CatalogInstaller::Result CatalogInstaller::uninstallCore(const std::string& id, const Progress& progress)
{
	return work(EsCatalogWork::UninstallCore, id, progress);
}
