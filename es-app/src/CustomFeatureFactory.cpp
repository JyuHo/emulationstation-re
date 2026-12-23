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
	void applyCommonAttributes(const Utils::Xml::Node& featureNode, CustomFeature& feature)
	{
		if (featureNode.hasAttribute("submenu"))
			feature.submenu = featureNode.attribute("submenu");

		if (featureNode.hasAttribute("preset"))
			feature.preset = featureNode.attribute("preset");

		if (featureNode.hasAttribute("preset-parameters"))
			feature.preset_parameters = featureNode.attribute("preset-parameters");

		if (featureNode.hasAttribute("group"))
			feature.group = featureNode.attribute("group");

		if (featureNode.hasAttribute("order"))
			feature.order = Utils::String::toInteger(featureNode.attribute("order"));

		if (featureNode.hasAttribute("requires"))
			feature.requiredSetting = featureNode.attribute("requires");
	}

	// Every <choice> becomes a selectable value. When the value attribute is
	// omitted, the name is normalized so it can be stored in the configuration.
	void loadChoices(const Utils::Xml::Node& featureNode, CustomFeature& feature)
	{
		for (const auto& value : featureNode.children("choice"))
		{
			if (!value.hasAttribute("name"))
				continue;

			CustomFeatureChoice cv;
			cv.name = value.attribute("name");

			if (value.hasAttribute("value"))
				cv.value = value.attribute("value");
			else
				cv.value = Utils::String::replace(cv.name, " ", "_");

			feature.choices.push_back(cv);
		}
	}
}   // namespace

bool CustomFeatures::loadFeatureNode(const Utils::Xml::Node& featureNode, CustomFeature& feature)
{
	// The name is mandatory; the stored value defaults to the name with spaces
	// replaced by underscores.
	if (!featureNode.hasAttribute("name"))
		return false;

	CustomFeature feat;
	feat.name = featureNode.attribute("name");

	if (featureNode.hasAttribute("description"))
		feat.description = featureNode.attribute("description");

	applyCommonAttributes(featureNode, feat);

	if (featureNode.hasAttribute("value"))
		feat.value = featureNode.attribute("value");
	else
		feat.value = Utils::String::replace(feat.name, " ", "_");

	loadChoices(featureNode, feat);

	// A feature without choices is only meaningful when it applies a preset.
	if (feat.choices.size() == 0 && feat.preset.empty())
		return false;

	feature = std::move(feat);
	return true;
}
