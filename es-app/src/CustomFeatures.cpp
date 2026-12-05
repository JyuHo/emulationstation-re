#include "CustomFeatures.h"

bool CustomFeatures::FeaturesLoaded = false;

CustomFeatures CustomFeatures::GlobalFeatures;
CustomFeatures CustomFeatures::SharedFeatures;
std::map<std::string, EmulatorData> CustomFeatures::EmulatorFeatures;

void CustomFeatures::sort()
{
	// std::sort is not always keeping the original sequence, when elements equals. Use stable_sort
	std::stable_sort(begin(), end(), [](const auto& feat1, const auto& feat2)
	    { return feat1.order < feat2.order; });
}

bool CustomFeatures::hasFeature(const std::string& name) const
{
	return any([name](const auto& x)
	    { return x.value == name; });
}

bool CustomFeatures::hasGlobalFeature(const std::string& name) const
{
	return any([name](const auto& x)
	    { return x.value == name || x.value == "global." + name; });
}
