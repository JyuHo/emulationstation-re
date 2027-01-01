#include "SystemData.h"

#include "EmulatorChoices.h"
#include "es_rust.h"
#include "es_rust_system_feature_checks.h"
#include "utils/RustText.h"

using Utils::RustText::view;

EsSystemFeatureChecksHost systemFeatureChecksHost(int* cheevosCache);

bool SystemData::isCurrentFeatureSupported(EmulatorFeatures::Features feature)
{
	return isFeatureSupported(getEmulator(), getCore(), feature);
}

bool SystemData::hasFeatures()
{
	const EsSystemFeatureChecksHost host = systemFeatureChecksHost(nullptr);
	return es_system_has_features(&host, this);
}

CustomFeatures SystemData::getCustomFeatures(std::string emulatorName, std::string coreName)
{
	CustomFeatures ret;
	const EsSystemFeatureChecksHost host = systemFeatureChecksHost(nullptr);
	const auto add = [](void* out, const void* feature) noexcept
	{ static_cast<CustomFeatures*>(out)->push_back(*static_cast<const CustomFeature*>(feature)); };
	es_system_custom_features(&host, this, view(emulatorName), view(coreName), &ret, add);
	return ret;
}

bool SystemData::isFeatureSupported(std::string emulatorName, std::string coreName, EmulatorFeatures::Features feature)
{
	const EsSystemFeatureChecksHost host = systemFeatureChecksHost(nullptr);
	return es_system_feature_supported(&host, this, view(emulatorName), view(coreName), static_cast<uint32_t>(feature));
}

bool SystemData::isNetplaySupported()
{
	const EsSystemFeatureChecksHost host = systemFeatureChecksHost(nullptr);
	return es_system_netplay_supported(&host, this);
}

std::string SystemData::getCompatibleCoreNames(EmulatorFeatures::Features feature)
{
	const EmulatorChoices choices(mEmulators);
	std::string ret;
	es_emulators_with(choices.get(), static_cast<uint32_t>(feature), &ret, Utils::RustText::append);
	return ret;
}

bool SystemData::isCheevosSupported()
{
	const EsSystemFeatureChecksHost host = systemFeatureChecksHost(&mIsCheevosSupported);
	return es_system_cheevos_supported(&host, this, mIsCheevosSupported);
}

bool SystemData::isNetplayActivated()
{
	return sSystemVector.any([](auto sys)
	    { return sys->isNetplaySupported(); });
}
