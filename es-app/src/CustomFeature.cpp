#include "CustomFeatures.h"
#include "SystemConf.h"
#include "utils/StringUtil.h"

#include <algorithm>

bool CustomFeature::isAvailable() const
{
	return requiredSetting.empty() || !SystemConf::getInstance()->get(requiredSetting).empty();
}

// with a required setting, only the choices it lists are offered
std::vector<CustomFeatureChoice> CustomFeature::availableChoices() const
{
	if (requiredSetting.empty())
		return choices;

	auto supported = Utils::String::split(SystemConf::getInstance()->get(requiredSetting), ' ', true);

	std::vector<CustomFeatureChoice> ret;
	for (const auto& choice : choices)
		if (std::find(supported.cbegin(), supported.cend(), choice.value) != supported.cend())
			ret.push_back(choice);

	return ret;
}
