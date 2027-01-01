#include "CustomFeatures.h"
#include "CustomFeaturesHost.h"

bool CustomFeatures::FeaturesLoaded = false;

CustomFeatures CustomFeatures::GlobalFeatures;
CustomFeatures CustomFeatures::SharedFeatures;
std::map<std::string, EmulatorData> CustomFeatures::EmulatorFeatures;

void CustomFeatures::sort()
{
	sortCustomFeatures(*this);
}

bool CustomFeatures::hasFeature(const std::string& name) const
{
	return customFeaturesHas(*this, name, false);
}

bool CustomFeatures::hasGlobalFeature(const std::string& name) const
{
	return customFeaturesHas(*this, name, true);
}
