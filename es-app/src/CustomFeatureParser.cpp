#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <algorithm>

CustomFeatures CustomFeatures::loadCustomFeatures(const Utils::Xml::Node& node)
{
	CustomFeatures ret;

	// The features attribute references shared features by value; only the
	// shared declarations carry the description, choices and order.
	if (node.hasAttribute("features"))
	{
		auto features = node.attribute("features");
		for (const auto& name : Utils::String::split(features, ','))
		{
			std::string featureValue = Utils::String::trim(name);

			auto it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
			    { return x.value == featureValue; });
			if (it != SharedFeatures.cend())
				ret.push_back(*it);
		}
	}

	Utils::Xml::Node customFeatures = node.child("features");
	if (!customFeatures)
		customFeatures = node;

	for (Utils::Xml::Node featureNode = customFeatures.firstChild(); featureNode; featureNode = featureNode.next())
	{
		std::string name = featureNode.name();
		if (name == "sharedFeature")
		{
			CustomFeature shared;
			if (loadSharedFeature(featureNode, shared))
				ret.push_back(shared);

			continue;
		}

		if (name != "feature")
			continue;

		CustomFeature feat;
		if (loadFeatureNode(featureNode, feat))
			ret.push_back(feat);
	}

	return ret;
}

bool CustomFeatures::loadSharedFeature(const Utils::Xml::Node& featureNode, CustomFeature& feature)
{
	// A shared reference can target the feature name or its value; the local
	// node may override the presentation attributes but not the choices.
	auto it = SharedFeatures.cend();

	if (featureNode.hasAttribute("name"))
	{
		std::string featureName = featureNode.attribute("name");
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureName](const CustomFeature& x)
		    { return x.name == featureName; });
	}

	if (it == SharedFeatures.cend() && featureNode.hasAttribute("value"))
	{
		std::string featureValue = featureNode.attribute("value");
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
		    { return x.value == featureValue; });
	}

	if (it == SharedFeatures.cend())
		return false;

	feature = *it;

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

	return true;
}
