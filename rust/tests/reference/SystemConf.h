#pragma once
#ifndef ES_REFERENCE_SYSTEM_CONF_H
#define ES_REFERENCE_SYSTEM_CONF_H

#include <map>
#include <set>
#include <string>

namespace Reference
{
	bool loadSystemConf(const std::string& mSystemConfFile, std::map<std::string, std::string>& confMap);
	bool saveSystemConf(const std::string& mSystemConfFile, std::map<std::string, std::string>& confMap, const std::set<std::string>& changedConf);
}   // namespace Reference

#endif   // ES_REFERENCE_SYSTEM_CONF_H
