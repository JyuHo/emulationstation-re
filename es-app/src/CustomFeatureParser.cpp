#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <algorithm>

CustomFeatures CustomFeatures::loadCustomFeatures(pugi::xml_node node)
{
	CustomFeatures ret;

	// The features attribute references shared features by value; only the
	// shared declarations carry the description, choices and order.
	if (node.attribute("features"))
	{
		auto features = node.attribute("features").value();
		for (const auto& name : Utils::String::split(features, ','))
		{
			std::string featureValue = Utils::String::trim(name);

			auto it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
			    { return x.value == featureValue; });
			if (it != SharedFeatures.cend())
				ret.push_back(*it);
		}
	}

	pugi::xml_node customFeatures = node.child("features");
	if (customFeatures == nullptr)
		customFeatures = node;

	for (pugi::xml_node featureNode = customFeatures.first_child(); featureNode; featureNode = featureNode.next_sibling())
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

bool CustomFeatures::loadSharedFeature(pugi::xml_node featureNode, CustomFeature& feature)
{
	// A shared reference can target the feature name or its value; the local
	// node may override the presentation attributes but not the choices.
	auto it = SharedFeatures.cend();

	if (featureNode.attribute("name"))
	{
		std::string featureName = featureNode.attribute("name").value();
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureName](const CustomFeature& x)
		    { return x.name == featureName; });
	}

	if (it == SharedFeatures.cend() && featureNode.attribute("value"))
	{
		std::string featureValue = featureNode.attribute("value").value();
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
		    { return x.value == featureValue; });
	}

	if (it == SharedFeatures.cend())
		return false;

	feature = *it;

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

	return true;
}
