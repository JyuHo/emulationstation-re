#include "SystemData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <vector>

using Utils::RustText::view;

namespace
{
	void copyCustoms(CustomFeatures& to, const CustomFeatures& from)
	{
		for (const CustomFeature& feature : from)
			to.push_back(feature);
	}

	void addCustoms(CustomFeatures& to, const void* const* customs, size_t count)
	{
		for (size_t i = 0; i < count; ++i)
			copyCustoms(to, *static_cast<const CustomFeatures*>(customs[i]));
	}

	void setEmulator(void* out, size_t emulator, uint32_t flags, const void* const* customs, size_t count) noexcept
	{
		EmulatorData& data = static_cast<std::vector<EmulatorData>*>(out)->at(emulator);
		data.features = static_cast<EmulatorFeatures::Features>(flags);
		data.customFeatures.clear();
		addCustoms(data.customFeatures, customs, count);
	}

	void setCore(void* out, size_t emulator, size_t core, uint32_t flags, bool netplay, const void* const* customs, size_t count) noexcept
	{
		CoreData& data = static_cast<std::vector<EmulatorData>*>(out)->at(emulator).cores.at(core);
		data.features = static_cast<EmulatorFeatures::Features>(flags);
		data.netplay = netplay;
		data.customFeatures.clear();
		addCustoms(data.customFeatures, customs, count);
	}
}   // namespace

bool SystemData::loadFeatures()
{
	if (mEmulators.size() == 0)
		return false;

	if (mIsCollectionSystem || hasPlatformId(PlatformIds::IMAGEVIEWER) || hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return false;

	for (auto& emul : mEmulators)
	{
		emul.features = EmulatorFeatures::Features::none;
		emul.customFeatures.clear();

		for (auto& core : emul.cores)
		{
			core.netplay = false;
			core.features = EmulatorFeatures::Features::none;
			core.customFeatures.clear();
		}
	}

	if (!CustomFeatures::FeaturesLoaded)
		return false;

	std::vector<EsText> emulatorNames;
	emulatorNames.reserve(mEmulators.size());
	std::vector<EsRuntimeFeatureCore> runtimeCores;
	for (size_t i = 0; i < mEmulators.size(); ++i)
	{
		emulatorNames.push_back(view(mEmulators[i].name));
		for (const CoreData& core : mEmulators[i].cores)
			runtimeCores.push_back({ i, view(core.name) });
	}

	std::vector<EsFeatureContribution> contributions;
	for (const auto& [name, data] : CustomFeatures::EmulatorFeatures)
	{
		auto add = [&](std::string_view core, std::string_view system, uint32_t flags, const void* custom)
		{ contributions.push_back({ view(name), view(core), view(system), flags, custom }); };
		add({}, {}, static_cast<uint32_t>(data.features), &data.customFeatures);
		for (const SystemFeature& feature : data.systemFeatures)
			add({}, feature.name, static_cast<uint32_t>(feature.features), &feature.customFeatures);
		for (const CoreData& core : data.cores)
		{
			add(core.name, {}, static_cast<uint32_t>(core.features), &core.customFeatures);
			for (const SystemFeature& feature : core.systemFeatures)
				add(core.name, feature.name, static_cast<uint32_t>(feature.features), &feature.customFeatures);
		}
	}

	const EsSystemFeaturesHost host = { &mEmulators, setEmulator, setCore };
	es_system_features_apply(view(getName()), { emulatorNames.data(), emulatorNames.size() }, runtimeCores.data(), runtimeCores.size(),
	    contributions.data(), contributions.size(), &host);
	return true;
}
