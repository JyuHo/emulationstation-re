#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <utility>

// Builds a CustomFeature from a <feature> element. The XML attributes are all
// optional; the factory only rejects entries that cannot produce a usable
// setting (no choices and no preset).
namespace
{
	// Copy the presentation and dependency attributes. They are used by the
	// menus to group the feature, order it, or hide it when a setting is off.
	void applyCommonAttributes(pugi::xml_node featureNode, CustomFeature& feature)
	{
		if (featureNode.attribute("submenu"))
			feature.submenu = featureNode.attribute("submenu").value();

		if (featureNode.attribute("preset"))
			feature.preset = featureNode.attribute("preset").value();

		if (featureNode.attribute("preset-parameters"))
			feature.preset_parameters = featureNode.attribute("preset-parameters").value();

		if (featureNode.attribute("group"))
			feature.group = featureNode.attribute("group").value();

		if (featureNode.attribute("order"))
			feature.order = Utils::String::toInteger(featureNode.attribute("order").value());

		if (featureNode.attribute("requires"))
			feature.requiredSetting = featureNode.attribute("requires").value();
	}

	// Every <choice> becomes a selectable value. When the value attribute is
	// omitted, the name is normalized so it can be stored in the configuration.
	void loadChoices(pugi::xml_node featureNode, CustomFeature& feature)
	{
		for (pugi::xml_node value = featureNode.child("choice"); value; value = value.next_sibling("choice"))
		{
			if (!value.attribute("name"))
				continue;

			CustomFeatureChoice cv;
			cv.name = value.attribute("name").value();

			if (value.attribute("value"))
				cv.value = value.attribute("value").value();
			else
				cv.value = Utils::String::replace(cv.name, " ", "_");

			feature.choices.push_back(cv);
		}
	}
}   // namespace

bool CustomFeatures::loadFeatureNode(pugi::xml_node featureNode, CustomFeature& feature)
{
	// The name is mandatory; the stored value defaults to the name with spaces
	// replaced by underscores.
	if (!featureNode.attribute("name"))
		return false;

	CustomFeature feat;
	feat.name = featureNode.attribute("name").value();

	if (featureNode.attribute("description"))
		feat.description = featureNode.attribute("description").value();

	applyCommonAttributes(featureNode, feat);

	if (featureNode.attribute("value"))
		feat.value = featureNode.attribute("value").value();
	else
		feat.value = Utils::String::replace(feat.name, " ", "_");

	loadChoices(featureNode, feat);

	// A feature without choices is only meaningful when it applies a preset.
	if (feat.choices.size() == 0 && feat.preset.empty())
		return false;

	feature = std::move(feat);
	return true;
}
