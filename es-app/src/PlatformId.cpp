// The platforms of the systems. Their names and their numbers are in Rust: rust/es-utils/src/platforms.rs
#include "PlatformId.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>

using Utils::RustText::text;
using Utils::RustText::view;

namespace PlatformIds
{
	static_assert(PLATFORM_COUNT == 166, "the platforms of platforms.rs are in the same order");

	PlatformId getPlatformId(const char* str)
	{
		if (str == nullptr)
			return PLATFORM_UNKNOWN;

		return static_cast<PlatformId>(es_platform_from_name(view(str)));
	}

	std::string getPlatformName(PlatformId id)
	{
		return text(es_platform_name(id));
	}

	std::string getPlatformNumbers(Service service, PlatformId id)
	{
		return text(es_platform_numbers(static_cast<int>(service), id));
	}

	bool isAnyPlatformKnown(Service service, const std::set<PlatformId>& ids)
	{
		return std::any_of(ids.cbegin(), ids.cend(), [service](PlatformId id)
		    { return es_platform_numbers(static_cast<int>(service), id).length > 0; });
	}

	static std::vector<ArcadeSystem> readArcadeSystems()
	{
		std::vector<ArcadeSystem> systems;
		EsArcadeSystem system;
		while (es_arcade_system(systems.size(), &system))
			systems.push_back({ system.number, text(system.shortName), text(system.name) });
		return systems;
	}

	const std::vector<ArcadeSystem>& getArcadeSystems()
	{
		static const std::vector<ArcadeSystem> systems = readArcadeSystems();
		return systems;
	}
}   // namespace PlatformIds
