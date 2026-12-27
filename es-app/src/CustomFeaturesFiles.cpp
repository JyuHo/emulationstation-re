#include "CustomFeatures.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/XmlDocument.h"
#include "Log.h"
#include "SystemConfigAdditions.h"

void CustomFeatures::loadAdditionnalFeatures(Utils::Xml::Node& srcSystems)
{
	// Every es_features_*.cfg file found next to the main file extends the
	// feature database; duplicates are merged by their key attribute.
	for (const auto& path : SystemConfigFile::findAdditions("es_features_"))
		loadAdditionalFeaturesFile(srcSystems, path);
}

void CustomFeatures::loadAdditionalFeaturesFile(Utils::Xml::Node& srcSystems, const std::string& path)
{
	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Could not parse " << Utils::FileSystem::getFileName(path) << " file!";
		return;
	}

	Utils::Xml::Node systemList = doc.root().child("features");
	if (!systemList)
	{
		LOG(LogError) << Utils::FileSystem::getFileName(path) << " is missing the <features> tag !";
		return;
	}

	es_features_merge(srcSystems.document(), srcSystems.index(), systemList.document(), systemList.index());
}
