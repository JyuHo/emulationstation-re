#pragma once
#ifndef ES_APP_SYSTEM_DATA_GROUPS_H
#define ES_APP_SYSTEM_DATA_GROUPS_H

// The groups of the systems to make at the start of ES.

#include "SystemData.h"

struct SystemGroup
{
	std::string name;
	SystemData* system;   // null: it is not one of the systems
	bool isHidden;
	std::vector<SystemData*> children;
};

struct SystemGroups
{
	std::vector<SystemData*> systems = SystemData::sSystemVector;
	std::vector<SystemData*> parents;   // they have the name of their group: they are in none
	std::vector<SystemData*> alone;     // the only one of its group, that does not need it
	std::vector<SystemGroup> groups;

	static SystemGroups find();   // what has to be done, before the systems change

	static const std::string& groupOf(const SystemData* system);   // empty if it is in no group
	static bool isUngrouped(const SystemData* system);             // the user does not want it in its group, or does not want this group
};

#endif   // ES_APP_SYSTEM_DATA_GROUPS_H
