// The host that gives SystemData, its emulators and its features to the checks of Rust.
#include "SystemData.h"
#include "es_rust_system_feature_checks.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	SystemData* asSystem(void* system)
	{
		return static_cast<SystemData*>(system);
	}

	const EmulatorData* emulatorAt(void* system, size_t emulator)
	{
		SystemData* data = asSystem(system);
		if (data == nullptr)
			return nullptr;

		const auto& emulators = data->getEmulators();
		return emulator < emulators.size() ? &emulators[emulator] : nullptr;
	}

	const CoreData* coreAt(void* system, size_t emulator, size_t core)
	{
		const EmulatorData* data = emulatorAt(system, emulator);
		return data != nullptr && core < data->cores.size() ? &data->cores[core] : nullptr;
	}
}   // namespace

EsSystemFeatureChecksHost systemFeatureChecksHost(int* cheevosCache)
{
	return {
		cheevosCache,
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isCollection(); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->hasPlatformId(PlatformIds::PLATFORM_IGNORE); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isGameSystem(); },
		[](void*, void* system) noexcept
		{ return asSystem(system) != nullptr && asSystem(system)->isGroupSystem(); },
		[](void*) noexcept
		{ return CustomFeatures::FeaturesLoaded; },
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    if (SystemData* data = asSystem(system))
			    appendText(data->getName(), out, append);
		},
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    SystemData* data = asSystem(system);
		    const SystemEnvironmentData* environment = data != nullptr ? data->getSystemEnvData() : nullptr;
		    if (environment == nullptr)
			    return false;

		    appendText(environment->mGroup, out, append);
		    return true;
		},
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    if (SystemData* data = asSystem(system))
			    appendText(data->getEmulator(), out, append);
		},
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    if (SystemData* data = asSystem(system))
			    appendText(data->getCore(), out, append);
		},
		[](void*, void* system, void* out, EsAppend append) noexcept
		{
		    SystemData* data = asSystem(system);
		    const SystemEnvironmentData* environment = data != nullptr ? data->getSystemEnvData() : nullptr;
		    if (environment == nullptr)
			    return false;

		    appendText(environment->mLaunchCommand, out, append);
		    return true;
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr ? data->getEmulators().size() : 0;
		},
		[](void*, void* system, size_t emulator, void* out, EsAppend append) noexcept
		{
		    if (const EmulatorData* data = emulatorAt(system, emulator))
			    appendText(data->name, out, append);
		},
		[](void*, void* system, size_t emulator) noexcept
		{
		    const EmulatorData* data = emulatorAt(system, emulator);
		    return data != nullptr ? static_cast<uint32_t>(data->features) : 0;
		},
		[](void*, void* system, size_t emulator) noexcept
		{
		    const EmulatorData* data = emulatorAt(system, emulator);
		    return data != nullptr ? data->customFeatures.size() : 0;
		},
		[](void*, void* system, size_t emulator, void* out, EsCustomFeatureAdd add) noexcept
		{
		    const EmulatorData* data = emulatorAt(system, emulator);
		    if (data == nullptr)
			    return;

		    for (const CustomFeature& feature : data->customFeatures)
			    add(out, &feature);
		},
		[](void*, const void* feature) noexcept
		{
		    return feature != nullptr ? static_cast<const CustomFeature*>(feature)->order : 0;
		},
		[](void*, void* system, size_t emulator) noexcept
		{
		    const EmulatorData* data = emulatorAt(system, emulator);
		    return data != nullptr ? data->cores.size() : 0;
		},
		[](void*, void* system, size_t emulator, size_t core, void* out, EsAppend append) noexcept
		{
		    if (const CoreData* data = coreAt(system, emulator, core))
			    appendText(data->name, out, append);
		},
		[](void*, void* system, size_t emulator, size_t core) noexcept
		{
		    const CoreData* data = coreAt(system, emulator, core);
		    return data != nullptr ? static_cast<uint32_t>(data->features) : 0;
		},
		[](void*, void* system, size_t emulator, size_t core) noexcept
		{
		    const CoreData* data = coreAt(system, emulator, core);
		    return data != nullptr && data->netplay;
		},
		[](void*, void* system, size_t emulator, size_t core) noexcept
		{
		    const CoreData* data = coreAt(system, emulator, core);
		    return data != nullptr ? data->customFeatures.size() : 0;
		},
		[](void*, void* system, size_t emulator, size_t core, void* out, EsCustomFeatureAdd add) noexcept
		{
		    const CoreData* data = coreAt(system, emulator, core);
		    if (data == nullptr)
			    return;

		    for (const CustomFeature& feature : data->customFeatures)
			    add(out, &feature);
		},
		[](void*) noexcept
		{ return SystemData::sSystemVector.size(); },
		[](void*, size_t place) noexcept -> void*
		{ return place < SystemData::sSystemVector.size() ? static_cast<void*>(SystemData::sSystemVector[place]) : nullptr; },
		[](void* context, int32_t value) noexcept
		{
		    if (context != nullptr)
			    *static_cast<int*>(context) = value;
		},
		[](void*, void* system) noexcept
		{
		    SystemData* child = asSystem(system);
		    return child != nullptr && child->isCheevosSupported();
		},
	};
}
