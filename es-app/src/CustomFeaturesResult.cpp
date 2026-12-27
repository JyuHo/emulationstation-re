#include "CustomFeaturesResult.h"

#include "CustomFeatures.h"
#include "es_rust.h"
#include "utils/RustText.h"

// The options are read in Rust: rust/es-utils/src/emulator_features.rs
namespace
{
	using Utils::RustText::text;

	CustomFeature toFeature(const EsFeature& from)
	{
		CustomFeature feature;
		feature.name = text(from.name);
		feature.value = text(from.value);
		feature.description = text(from.description);
		feature.submenu = text(from.submenu);
		feature.preset = text(from.preset);
		feature.preset_parameters = text(from.presetParameters);
		feature.group = text(from.group);
		feature.requiredSetting = text(from.requiredSetting);
		feature.order = from.order;
		for (size_t i = 0; i < from.choiceCount; ++i)
			feature.choices.push_back({ text(from.choices[i].name), text(from.choices[i].value) });
		return feature;
	}

	CustomFeatures toFeatures(const EsFeatureSet& set)
	{
		CustomFeatures features;
		for (size_t i = 0; i < set.featureCount; ++i)
			features.push_back(toFeature(set.features[i]));
		return features;
	}

	// SystemFeature, CoreData and EmulatorData have these in common
	template <typename Data>
	Data toData(const EsFeatureSet& set)
	{
		Data data;
		data.name = text(set.name);
		data.features = static_cast<EmulatorFeatures::Features>(set.flags);
		data.customFeatures = toFeatures(set);
		return data;
	}

	// The cores and the systems come after their emulator
	void addFeatures(void* out, const EsFeatureSet* set) noexcept
	{
		EmulatorData*& emulator = *static_cast<EmulatorData**>(out);
		switch (set->owner)
		{
		case ES_FEATURES_SHARED:
			CustomFeatures::SharedFeatures = toFeatures(*set);
			break;
		case ES_FEATURES_GLOBAL:
			CustomFeatures::GlobalFeatures = toFeatures(*set);
			break;
		case ES_FEATURES_EMULATOR:
			emulator = &(CustomFeatures::EmulatorFeatures[text(set->name)] = toData<EmulatorData>(*set));
			break;
		case ES_FEATURES_EMULATOR_SYSTEM:
			emulator->systemFeatures.push_back(toData<SystemFeature>(*set));
			break;
		case ES_FEATURES_CORE:
			emulator->cores.push_back(toData<CoreData>(*set));
			break;
		case ES_FEATURES_CORE_SYSTEM:
			emulator->cores.back().systemFeatures.push_back(toData<SystemFeature>(*set));
			break;
		}
	}
}   // namespace

void CustomFeaturesResult::read(const Utils::Xml::Node& features)
{
	EmulatorData* last = nullptr;
	es_features_read(features.document(), features.index(), &last, addFeatures);
}
