// The host that gives the values of the custom features to the lookups and the order of Rust.
#include "CustomFeaturesHost.h"

#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

namespace
{
	using Utils::RustText::view;

	std::vector<EsText> valueViews(const CustomFeatures& features)
	{
		std::vector<EsText> values;
		values.reserve(features.size());
		for (const CustomFeature& feature : features)
			values.push_back(view(feature.value));
		return values;
	}
}   // namespace

void sortCustomFeatures(CustomFeatures& features)
{
	std::vector<int32_t> orders;
	for (const CustomFeature& feature : features)
		orders.push_back(feature.order);

	std::vector<size_t> places(orders.size());
	es_custom_features_sorted_places(orders.data(), orders.size(), places.data());
	CustomFeatures sorted;
	for (size_t place : places)
		sorted.push_back(features[place]);
	features.swap(sorted);
}

bool customFeaturesHas(const CustomFeatures& features, const std::string& name, bool global)
{
	const std::vector<EsText> values = valueViews(features);
	return es_custom_features_has({ values.data(), values.size() }, view(name), global);
}
