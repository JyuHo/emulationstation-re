#pragma once
#ifndef ES_APP_CUSTOM_FEATURES_HOST_H
#define ES_APP_CUSTOM_FEATURES_HOST_H

#include "CustomFeatures.h"

// The rules of the custom features, decided by Rust (rust/es-utils/src/custom_features.rs).
bool customFeatureAvailable(const CustomFeature& feature);
std::vector<CustomFeatureChoice> customFeatureChoices(const CustomFeature& feature);
void sortCustomFeatures(CustomFeatures& features);
bool customFeaturesHas(const CustomFeatures& features, const std::string& name, bool global);

#endif   // ES_APP_CUSTOM_FEATURES_HOST_H
