#include "SaveStateConfigFile.h"
#include "utils/StringUtil.h"
#include "utils/XmlNode.h"

namespace
{
	std::string readXmlValue(const Utils::Xml::Node& node, const std::string& name, const std::string& defaultValue = "")
	{
		if (node.hasAttribute(name))
			return node.attribute(name);

		if (const auto child = node.child(name))
			return child.text();

		return defaultValue;
	}

}   // namespace

std::shared_ptr<SaveStateConfig> SaveStateConfigFile::readEmulator(const Utils::Xml::Node& emulatorNode)
{
	if (!emulatorNode.hasAttribute("name"))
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

	for (const auto& coreNode : emulatorNode.children("core"))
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
