#ifndef EMULATIONSTATION_ALL_SYSTEMCONF_H
#define EMULATIONSTATION_ALL_SYSTEMCONF_H

#include "es_rust_settings.h"

#include <string>
#include <vector>

class SystemConf 
{
public:
	static SystemConf* getInstance();
	
	static bool getIncrementalSaveStates();
	static bool getIncrementalSaveStatesUseCurrentSlot();

	bool saveSystemConf();

	std::string get(const std::string& name);
	std::vector<std::string> getKeysStartingWith(const std::string &prefix);
    bool set(const std::string &name, const std::string &value);

	bool getBool(const std::string &name, bool defaultValue = false);
	bool setBool(const std::string &name, bool value);

private:
	SystemConf();
	static SystemConf* sInstance;

	EsConfig* mConfig = nullptr;   // null: the values are in es_settings.cfg
};


#endif //EMULATIONSTATION_ALL_SYSTEMCONF_H
