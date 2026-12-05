#include "SaveStateConfigFile.h"
#include "utils/StringUtil.h"

#include <pugixml.hpp>

namespace
{
	std::string readXmlValue(const pugi::xml_node& node, const std::string& name, const std::string& defaultValue = "")
	{
		auto attr = node.attribute(name.c_str());
		if (attr)
			return attr.value();

		auto child = node.child(name.c_str());
		if (child)
			return child.text().get();

		return defaultValue;
	}

}   // namespace

std::shared_ptr<SaveStateConfig> SaveStateConfigFile::readEmulator(const pugi::xml_node& emulatorNode)
{
	if (!emulatorNode.attribute("name"))
		return nullptr;

	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = readXmlValue(emulatorNode, "name");
	config->enabled = readXmlValue(emulatorNode, "enabled") != "false";
	config->directory = readXmlValue(emulatorNode, "directory", "{{system}}");
	config->defaultCoreDirectory = readXmlValue(emulatorNode, "defaultCoreDirectory");
	config->file = readXmlValue(emulatorNode, "file");
	config->romGroup = Utils::String::toInteger(readXmlValue(emulatorNode, "romGroup", "1"));
	config->slotGroup = Utils::String::toInteger(readXmlValue(emulatorNode, "slotGroup", "2"));
	config->extraGroup = Utils::String::toInteger(readXmlValue(emulatorNode, "extraGroup", "0"));
	config->image = readXmlValue(emulatorNode, "image");
	config->nofileextension = readXmlValue(emulatorNode, "nofileextension", "true") == "true";
	config->firstslot = Utils::String::toInteger(readXmlValue(emulatorNode, "firstslot", "0"));
	config->autosave = readXmlValue(emulatorNode, "autosave", "false") == "true";
	config->autosave_file = readXmlValue(emulatorNode, "autosave_file");
	config->autosave_image = readXmlValue(emulatorNode, "autosave_image");
	config->incremental = readXmlValue(emulatorNode, "incremental") == "true";
	config->gameKey = readXmlValue(emulatorNode, "gameKey", "rom");
	config->racommands = false;

	for (pugi::xml_node coreNode = emulatorNode.child("core"); coreNode; coreNode = coreNode.next_sibling("core"))
	{
		SaveStateCoreConfig core;
		core.name = readXmlValue(coreNode, "name");
		if (core.name.empty())
			continue;

		core.enabled = readXmlValue(coreNode, "enabled", "true") != "false";
		core.system = readXmlValue(coreNode, "system");
		core.directory = readXmlValue(coreNode, "directory", "");
		if (core.enabled && core.directory.empty())
			continue;

		config->coreConfigs.push_back(core);
	}

	return config;
}
