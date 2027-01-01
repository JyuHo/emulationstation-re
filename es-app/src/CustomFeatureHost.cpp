// The host that gives the settings of the custom features to the rules of Rust.
#include "CustomFeaturesHost.h"

#include "SystemConf.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	void settingGet(void*, EsText key, void* out, EsAppend append)
	{
		const std::string value = SystemConf::getInstance()->get(text(key));
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	const EsCustomFeatureSettingsHost kSettingsHost = { nullptr, settingGet };

	void addChoice(void* out, EsText name, EsText value)
	{
		static_cast<std::vector<CustomFeatureChoice>*>(out)->push_back({ text(name), text(value) });
	}
}   // namespace

bool customFeatureAvailable(const CustomFeature& feature)
{
	return es_custom_feature_available(view(feature.requiredSetting), &kSettingsHost);
}

std::vector<CustomFeatureChoice> customFeatureChoices(const CustomFeature& feature)
{
	std::vector<EsCustomFeatureChoiceView> views;
	views.reserve(feature.choices.size());
	for (const CustomFeatureChoice& choice : feature.choices)
		views.push_back({ view(choice.name), view(choice.value) });

	std::vector<CustomFeatureChoice> ret;
	es_custom_feature_choices(view(feature.requiredSetting), views.data(), views.size(), &kSettingsHost, &ret, addChoice);
	return ret;
}
