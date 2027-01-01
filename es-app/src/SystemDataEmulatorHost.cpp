// The host that gives the emulators and the platforms of a system to the rules of Rust.
#include "SystemDataEmulatorHost.h"

#include "CustomFeatures.h"
#include "SystemData.h"
#include "es_rust_app_custom_filters.h"

#include <cstdint>

bool systemHasEmulatorSelection(bool isCollection, bool ignoresPlatform, const std::vector<EmulatorData>& emulators)
{
	std::vector<EsAppEmulatorCores> cores;
	cores.reserve(emulators.size());
	for (const EmulatorData& emulator : emulators)
		cores.push_back({ emulator.cores.size() });
	return es_emulators_has_selection(isCollection, ignoresPlatform, cores.data(), cores.size());
}

bool systemExtractsHashesFromArchives(const SystemEnvironmentData* environment)
{
	std::vector<uint32_t> platforms;
	if (environment != nullptr)
		for (const PlatformIds::PlatformId id : environment->mPlatformIds)
			platforms.push_back(static_cast<uint32_t>(id));
	return es_platforms_extract_hashes(platforms.data(), platforms.size());
}
