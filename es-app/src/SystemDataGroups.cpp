// System groups.
//
// Groups are virtual systems made of child systems; these helpers resolve the
// group name, its children and the parent group of a child.
#include "SystemDataGroups.h"

#include "Settings.h"

const std::string& SystemGroups::groupOf(const SystemData* system)
{
	// a system without an environment is in no group
	static const std::string none;
	const SystemEnvironmentData* environment = system->getSystemEnvData();
	return environment != nullptr ? environment->mGroup : none;
}

bool SystemGroups::isUngrouped(const SystemData* system)
{
	return Settings::getInstance()->getBool(groupOf(system) + ".ungroup") || Settings::getInstance()->getBool(system->getName() + ".ungroup");
}

bool SystemData::isGroupChildSystem()
{
	return !SystemGroups::groupOf(this).empty() && !mEnvData->mAutoUngroup && !SystemGroups::isUngrouped(this);
}

std::unordered_set<std::string> SystemData::getGroupChildSystemNames(const std::string& groupName)
{
	std::unordered_set<std::string> names;

	for (const auto& sys : SystemData::sSystemVector)
		if (sys->mEnvData != nullptr && sys->mEnvData->mGroup == groupName)
			names.insert(sys->getName());

	return names;
}

SystemData* SystemData::getParentGroupSystem()
{
	if (!isGroupChildSystem() || isGroupSystem())
		return this;

	for (const auto& sys : SystemData::sSystemVector)
		if (sys->isGroupSystem() && sys->getName() == mEnvData->mGroup)
			return sys;

	return this;
}
