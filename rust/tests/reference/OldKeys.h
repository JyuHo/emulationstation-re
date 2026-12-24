#pragma once
#ifndef ES_REFERENCE_OLD_KEYS_H
#define ES_REFERENCE_OLD_KEYS_H

#include "KeyboardMapping.h"

#include <string>
#include <vector>

// The C++ code that es-utils/src/keyboard.rs replaced.
extern std::vector<std::string> targetOrders;

class OldKeys
{
  public:
	static KeyMappingFile fromP2k(const std::string& fileName);
	static std::string toTargetString(const KeyMappingFile::KeyMapping& mapping);

	static bool checkTriggerExists(const std::string& target, const std::string& type);
	static bool checkTargetExists(const std::string& target);
	static std::string getTriggerFromP2k(const std::string& target);
	static std::string getTargetFromP2k(const std::string& target);

	class KeyName
	{
	  public:
		KeyName(const std::string& k, const std::string& p2k = "", const std::string& p2kAlt = "");

		std::string key;
		std::string p2kname;
		std::string p2knameAlt;
	};

	static std::vector<KeyName> keyMap;
	static std::vector<KeyName> triggerNames;
};

#endif   // ES_REFERENCE_OLD_KEYS_H
