#include "CustomFeatures.h"
#include "CustomFeaturesHost.h"

bool CustomFeature::isAvailable() const
{
	return customFeatureAvailable(*this);
}

// with a required setting, only the choices it lists are offered
std::vector<CustomFeatureChoice> CustomFeature::availableChoices() const
{
	return customFeatureChoices(*this);
}
