#include "CustomFeatures.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Paths.h"

void CustomFeatures::loadAdditionnalFeatures(pugi::xml_node& srcSystems)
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

void CustomFeatures::loadAdditionalFeaturesFile(pugi::xml_node& srcSystems, const std::string& path)
{
	if (Utils::FileSystem::getExtension(path) != ".cfg" || !Utils::String::startsWith(Utils::FileSystem::getFileName(path), "es_features_"))
		return;

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());
	if (!res)
	{
		LOG(LogError) << "Could not parse " << Utils::FileSystem::getFileName(path) << " file!";
		return;
	}

	pugi::xml_node systemList = doc.child("features");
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

void CustomFeatures::mergeSharedFeatures(pugi::xml_node& srcSystems, pugi::xml_node systemList)
{
	pugi::xml_node sharedFeaturesToAdd = systemList.child("sharedFeatures");
	if (!sharedFeaturesToAdd)
		return;

	pugi::xml_node sharedFeatures = srcSystems.child("sharedFeatures");
	if (sharedFeatures)
		importXmlElements(sharedFeaturesToAdd, "feature", sharedFeatures, "value");
	else
		srcSystems.append_copy(sharedFeaturesToAdd);
}

void CustomFeatures::mergeGlobalFeatures(pugi::xml_node& srcSystems, pugi::xml_node systemList)
{
	// Global features can reference shared features; both element names are
	// merged so an override file can replace either form.
	pugi::xml_node globalFeaturesToAdd = systemList.child("globalFeatures");
	if (!globalFeaturesToAdd)
		return;

	pugi::xml_node globalFeatures = srcSystems.child("globalFeatures");
	if (!globalFeatures)
	{
		srcSystems.append_copy(globalFeaturesToAdd);
		return;
	}

	importXmlElements(globalFeaturesToAdd, "sharedFeature", globalFeatures, "value");
	importXmlElements(globalFeaturesToAdd, "feature", globalFeatures, "value");
}
