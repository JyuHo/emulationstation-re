#include "catalog/CatalogReading.h"

#include "utils/RustTexts.h"

#include <utility>

namespace catalog
{
	using Utils::RustText::text;
	using Utils::RustText::texts;
	using Utils::RustText::view;

	static void addEmulator(void* out, const EsCatalogEmulator* item) noexcept
	{
		Emulator emulator{ text(item->id), text(item->name), text(item->description), text(item->homepage),
			text(item->license), text(item->logo), texts(item->systems), texts(item->binaries), {} };
		for (size_t i = 0; i < item->builds.count; ++i)
		{
			const EsBuild& build = item->builds.items[i];
			emulator.builds.push_back({ static_cast<BuildType>(build.kind), text(build.url), text(build.version),
			    text(build.sha256), build.size, text(build.program), text(build.portableMark), text(build.reference), text(build.remote) });
		}
		static_cast<CatalogReading*>(out)->catalog.emulators.push_back(std::move(emulator));
	}

	static void addCore(void* out, const EsCatalogCore* core) noexcept
	{
		static_cast<CatalogReading*>(out)->catalog.cores.push_back({ text(core->id), text(core->name), text(core->description),
		    texts(core->systems), text(core->url), text(core->version) });
	}

	static void setCoreInfo(void* out, EsText url) noexcept
	{
		static_cast<CatalogReading*>(out)->catalog.coreInfoUrl = text(url);
	}

	static void setError(void* out, EsText error) noexcept
	{
		static_cast<CatalogReading*>(out)->error = text(error);
	}

	EsCatalogReader CatalogReading::reader()
	{
		return { this, addEmulator, addCore, setCoreInfo, setError };
	}

	std::vector<EsBuild> viewsOf(const std::vector<Build>& builds)
	{
		std::vector<EsBuild> views;
		views.reserve(builds.size());
		for (const Build& build : builds)
			views.push_back({ static_cast<EsBuildKind>(build.type), view(build.url), view(build.version), view(build.sha256), build.size,
			    view(build.exec), view(build.portableMark), view(build.ref), view(build.remote) });
		return views;
	}
}   // namespace catalog
