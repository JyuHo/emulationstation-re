#pragma once
#ifndef ES_APP_CUSTOM_FEATURES_RESULT_H
#define ES_APP_CUSTOM_FEATURES_RESULT_H

#include "utils/XmlNode.h"

namespace CustomFeaturesResult
{
	// Puts the options of an element <features> in the lists of CustomFeatures, that must be empty
	void read(const Utils::Xml::Node& features);
}   // namespace CustomFeaturesResult

#endif   // ES_APP_CUSTOM_FEATURES_RESULT_H
