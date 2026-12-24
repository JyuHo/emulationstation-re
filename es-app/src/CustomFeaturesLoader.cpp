#include "CustomFeatures.h"
#include "CustomFeaturesResult.h"
#include "utils/XmlDocument.h"
#include "Log.h"
#include "Paths.h"

bool CustomFeatures::loadEsFeaturesFile()
{
	EmulatorFeatures.clear();
	FeaturesLoaded = false;

	GlobalFeatures.clear();
	SharedFeatures.clear();

	std::string path = Paths::findSystemFile("es_features.cfg");
	if (path.empty())
		return false;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Could not parse es_features.cfg file!";
		LOG(LogError) << error;
		return false;
	}

	Utils::Xml::Node systemList = doc.root().child("features");
	if (!systemList)
	{
		LOG(LogError) << "es_features.cfg is missing the <features> tag!";
		return false;
	}

	loadAdditionnalFeatures(systemList);

	CustomFeaturesResult::read(systemList);
	FeaturesLoaded = true;
	return true;
}
