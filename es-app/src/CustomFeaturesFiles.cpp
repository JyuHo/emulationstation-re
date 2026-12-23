#include "CustomFeatures.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "Log.h"
#include "Paths.h"

void CustomFeatures::loadAdditionnalFeatures(Utils::Xml::Node& srcSystems)
{
	std::vector<std::string> rootPaths = { Paths::getConfigPath(), Paths::getEmulationStationPath() };
	rootPaths.insert(rootPaths.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
	rootPaths.insert(rootPaths.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());

	// Every es_features_*.cfg file found next to the main file extends the
	// feature database; duplicates are merged by their key attribute.
	for (const auto& rootPath : VectorHelper::distinct(rootPaths, [](const auto& x)
	         { return x; }))
		for (const auto& customPath : Utils::FileSystem::getDirContent(rootPath, false, false))
			loadAdditionalFeaturesFile(srcSystems, customPath);
}

void CustomFeatures::loadAdditionalFeaturesFile(Utils::Xml::Node& srcSystems, const std::string& path)
{
	if (Utils::FileSystem::getExtension(path) != ".cfg" || !Utils::String::startsWith(Utils::FileSystem::getFileName(path), "es_features_"))
		return;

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

	mergeSharedFeatures(srcSystems, systemList);
	mergeGlobalFeatures(srcSystems, systemList);

	// import emulators
	importXmlElements(systemList, "emulator", srcSystems);
}

void CustomFeatures::mergeSharedFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList)
{
	Utils::Xml::Node sharedFeaturesToAdd = systemList.child("sharedFeatures");
	if (!sharedFeaturesToAdd)
		return;

	Utils::Xml::Node sharedFeatures = srcSystems.child("sharedFeatures");
	if (sharedFeatures)
		importXmlElements(sharedFeaturesToAdd, "feature", sharedFeatures, "value");
	else
		srcSystems.appendCopy(sharedFeaturesToAdd);
}

void CustomFeatures::mergeGlobalFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList)
{
	// Global features can reference shared features; both element names are
	// merged so an override file can replace either form.
	Utils::Xml::Node globalFeaturesToAdd = systemList.child("globalFeatures");
	if (!globalFeaturesToAdd)
		return;

	Utils::Xml::Node globalFeatures = srcSystems.child("globalFeatures");
	if (!globalFeatures)
	{
		srcSystems.appendCopy(globalFeaturesToAdd);
		return;
	}

	importXmlElements(globalFeaturesToAdd, "sharedFeature", globalFeatures, "value");
	importXmlElements(globalFeaturesToAdd, "feature", globalFeatures, "value");
}
