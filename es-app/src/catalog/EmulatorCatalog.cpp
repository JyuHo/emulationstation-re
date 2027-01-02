// The model of the catalog. The rules are in Rust: rust/es-utils/src/catalog.rs
#include "catalog/EmulatorCatalog.h"

#include "catalog/CatalogReading.h"
#include "utils/RustText.h"

#include <vector>

#ifndef _WIN32
#include <sys/utsname.h>
#endif

namespace catalog
{
	using Utils::RustText::text;
	using Utils::RustText::view;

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

	const Build* preferredBuild(const Emulator& emulator, bool flatpakAvailable)
	{
		const std::vector<EsBuild> builds = viewsOf(emulator.builds);
		const int32_t index = es_catalog_preferred_build({ builds.data(), builds.size() }, flatpakAvailable);
		return index >= 0 && static_cast<size_t>(index) < builds.size() ? &emulator.builds[index] : nullptr;
	}
}
