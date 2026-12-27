// The C++ code that es-utils/src/state_layouts.rs replaced.
#include "reference/OldSaveStates.h"

#include "es_rust.h"
#include "utils/StringUtil.h"

#include <algorithm>

namespace OldStates
{
SaveStateConfig::SaveStateConfig()
{
	enabled = true;
	nofileextension = true;
	gameKey = "rom";
	firstslot = 0;
	romGroup = 1;    // should be computed (but always 1)
	slotGroup = 2;   // should be computed (but always 2)
	extraGroup = 0;
	incremental = false;
	autosave = false;
	racommands = false;
}

static std::shared_ptr<SaveStateConfig> _default;

std::shared_ptr<SaveStateConfig> SaveStateConfig::Default()
{
	if (_default == nullptr)
	{
		_default = std::make_shared<SaveStateConfig>();
		_default->directory = "{{system}}";
		_default->file = "{{romfilename}}.state{{slot}}";
		_default->image = "{{romfilename}}.state{{slot}}.png";
		_default->nofileextension = true;
		_default->firstslot = 0;
		_default->romGroup = 1; // should be computed (but always 1)
		_default->slotGroup = 2; // should be computed (but always 2)
		_default->incremental = true;
		_default->autosave = true;
		_default->autosave_file = "{{romfilename}}.state.auto";			
		_default->autosave_image = "{{romfilename}}.state.auto.png";
		_default->racommands = true;
	}

	return _default;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Pcsx2()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "pcsx2";
	config->core = "pcsx2";
	config->gameKey = "ps2";
	config->directory = "{{system}}/pcsx2/sstates";
	config->file = "{{ps2serial}} ({{crc}}).{{slot00}}.p2s";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 3;
	config->extraGroup = 2;
	config->incremental = false;
	config->autosave = false;
	config->racommands = false;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Dolphin()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "dolphin";
	config->core = "dolphin";
	config->gameKey = "dolphin";
	config->directory = "dolphin/StateSaves";
	config->file = "{{dolphinid}}.s{{slot00}}";
	config->image = "";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = false;
	config->autosave = true;
	config->autosave_file = "{{dolphinid}}.sav";
	config->autosave_image = "";
	config->racommands = false;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::DuckStation()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "duckstation";
	config->gameKey = "ps1";
	config->directory = "{{system}}/duckstation";
	config->file = "{{ps1serial}}_{{slot0}}.sav";
	config->image = "{{ps1serial}}_{{slot0}}.sav.png";
	config->nofileextension = false;
	config->firstslot = 1;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = true;
	config->autosave = true;
	config->autosave_file = "{{ps1serial}}_resume.sav";
	config->autosave_image = "{{ps1serial}}_resume.sav.png";
	config->racommands = false;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Psp()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "ppsspp";
	config->gameKey = "psp";
	config->directory = "psp/PPSSPP_STATE";
	config->file = "{{pspprefix}}_{{slot0}}.ppst";
	config->image = "{{pspprefix}}_{{slot0}}.jpg";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::N64()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "mupen64plus";
	config->gameKey = "n64prefix";
	config->directory = "n64";
	config->file = "{{n64prefix}}.st{{slot}}";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::N64Name()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "mupen64plus";
	config->gameKey = "n64name";
	config->directory = "n64";
	config->file = "{{n64name}}.st{{slot}}";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Azahar()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "azahar";
	config->gameKey = "3ds";
	config->directory = "3ds/azahar-emu/states";
	config->file = "{{3dsprogramid}}.{{slot2d}}.cst";
	config->nofileextension = false;
	config->firstslot = 1;
	config->incremental = true;
	return config;
}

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

std::shared_ptr<SaveStateConfig> readEmulator(const Utils::Xml::Node& emulatorNode)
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

namespace
{
	// Layouts ES knows without an es_savestates.cfg entry for the emulator.
	struct BuiltinSaveStateConfig
	{
		const char* emulator;
		std::shared_ptr<SaveStateConfig> (*create)();
	};

	constexpr BuiltinSaveStateConfig builtinSaveStateConfigs[] = {
		{ "pcsx2", &SaveStateConfig::Pcsx2 },
		{ "dolphin", &SaveStateConfig::Dolphin },
		{ "duckstation", &SaveStateConfig::DuckStation },
		{ "ppsspp", &SaveStateConfig::Psp },
		{ "mupen64plus", &SaveStateConfig::N64 },
		{ "mupen64plus", &SaveStateConfig::N64Name },
		{ "azahar", &SaveStateConfig::Azahar },
	};

	constexpr size_t builtinSaveStateConfigCount = sizeof(builtinSaveStateConfigs) / sizeof(builtinSaveStateConfigs[0]);
}   // namespace

using Configs = std::map<std::string, std::shared_ptr<SaveStateConfig>>;

static std::shared_ptr<SaveStateConfig> getSaveStateConfig(const Configs& mSaveStateConfigs, const std::string& emulator)
{
	auto it = mSaveStateConfigs.find(emulator);
	if (it != mSaveStateConfigs.cend() && it->second->enabled)
		return it->second;

	return nullptr;
}

std::vector<std::shared_ptr<SaveStateConfig>> getSaveStateConfigs(const SaveStateLayouts::System& system, const Utils::Xml::Node& savestates)
{
	Configs configs;
	for (Utils::Xml::Node emulatorNode = savestates.firstChild(); emulatorNode; emulatorNode = emulatorNode.next())
	{
		if (emulatorNode.name() == std::string("emulator"))
		{
			auto emul = readEmulator(emulatorNode);
			if (emul != nullptr)
				configs[emul->emulator] = emul;
		}
	}

std::vector<std::shared_ptr<SaveStateConfig>> ret;

	if (!savestates)
	{
		ret.push_back(SaveStateConfig::Default());

		for (const SaveStateLayouts::Emulator& emul : system.emulators)
			for (const BuiltinSaveStateConfig& config : builtinSaveStateConfigs)
				if (emul.name == config.emulator)
					ret.push_back(config.create());

		return ret;
	}

	auto systemName = system.name;
	auto defaultEmulator = system.defaultEmulator;
	auto defaultCore = system.defaultCore;

	bool hasBuiltin[builtinSaveStateConfigCount] = {};

	for (const SaveStateLayouts::Emulator& emul : system.emulators)
	{
		auto pInfo = getSaveStateConfig(configs, emul.name);
		for (size_t i = 0; i < builtinSaveStateConfigCount; ++i)
			if (emul.name == builtinSaveStateConfigs[i].emulator)
				hasBuiltin[i] = true;

		if (pInfo == nullptr || !pInfo->enabled)
			continue;

		bool splittedCores = pInfo->directory.find("{{core}}") != std::string::npos;

		if (emul.cores.size() == 0 || !splittedCores)
		{
			if (!pInfo->defaultCoreDirectory.empty())
			{
				auto copy = std::make_shared<SaveStateConfig>(*pInfo);
				copy->directory = pInfo->defaultCoreDirectory;
				ret.push_back(copy);
			}
			else
				ret.push_back(pInfo);

			continue;
		}

		for (const std::string& core : emul.cores)
		{
			auto coreConf = std::find_if(pInfo->coreConfigs.cbegin(), pInfo->coreConfigs.cend(), [core, systemName](const SaveStateCoreConfig& x)
			    { return x.name == core && x.system == systemName; });
			if (coreConf == pInfo->coreConfigs.cend())
				coreConf = std::find_if(pInfo->coreConfigs.cbegin(), pInfo->coreConfigs.cend(), [core, systemName](const SaveStateCoreConfig& x)
				    { return x.name == core; });

			if (coreConf != pInfo->coreConfigs.cend() && !coreConf->enabled)
				continue;

			auto copy = std::make_shared<SaveStateConfig>(*pInfo);
			copy->core = core;

			if (coreConf != pInfo->coreConfigs.cend() && !coreConf->directory.empty())
				copy->directory = coreConf->directory;
			else if (!pInfo->defaultCoreDirectory.empty() && emul.name == defaultEmulator && core == defaultCore)
				copy->directory = pInfo->defaultCoreDirectory;

			ret.push_back(copy);
		}
	}

	// A user es_savestates.cfg may only describe RetroArch. Keep the built-in
	// layouts available when the user did not define (or explicitly disable)
	// those emulators.
	auto explicitlyConfigured = [&configs](const std::string& emulator)
	{
		return configs.find(emulator) != configs.cend();
	};

	for (size_t i = 0; i < builtinSaveStateConfigCount; ++i)
		if (hasBuiltin[i] && !explicitlyConfigured(builtinSaveStateConfigs[i].emulator))
			ret.push_back(builtinSaveStateConfigs[i].create());

	return ret;
}

static std::string _changeCommandlineArgument(const std::string& commandLine, const std::string& parameter, const std::string& value)
{
	size_t corePos = commandLine.find(parameter.c_str());
	if (corePos != std::string::npos) 
	{
		corePos += parameter.length();

		while (corePos < commandLine.length() && commandLine[corePos] == ' ')
			corePos++;

		int count = 0;
		while (corePos + count < commandLine.length() && commandLine[corePos+ count] != ' ')
			count++;

		std::string argument = commandLine;

		if (count > 0)
			argument = argument.erase(corePos, count);

		argument = argument.insert(corePos, value);
		return argument;
	}

	return commandLine;
}

std::string command(const std::string& command, const EsStateStart& start, const std::string& fileName, const std::string& emulator, const std::string& core)
{
	const int slot = start.slot;
	const int nextSlot = start.nextSlot;
	const bool racommands = start.isRetroArch;
	const bool supportsIncremental = start.canIncrement;
	std::string cmd = command;

	if (start.changesEmulator)
	{
		cmd = _changeCommandlineArgument(cmd, "-emulator", emulator);
		cmd = _changeCommandlineArgument(cmd, "-core", core);
	}

	if (slot == -99)
	{
		if (nextSlot > 0 && !start.usesCurrentSlot && supportsIncremental)
			return cmd + " -state_slot " + std::to_string(nextSlot);

		return cmd;
	}

	const bool incrementalSaveStates = start.increments && supportsIncremental;

	if (slot == -1) // Run current AutoSave
	{
		if (racommands || fileName.empty())
			cmd = cmd + " -autosave 1 -state_slot " + std::to_string(nextSlot);
		else
			cmd = cmd + " -state_slot " + std::to_string(nextSlot) + " -state_file \"" + fileName + "\"";
	}
	else
	{
		if (slot == -2) // Run new game without AutoSave
		{
			cmd = cmd + " -autosave 0 -state_slot " + std::to_string(nextSlot);
		}
		else if (incrementalSaveStates)
		{
			if (racommands)
			{
				cmd = cmd + " -state_slot " + std::to_string(nextSlot); // slot

				// Run game, and activate AutoSave to load it
				if (!fileName.empty())
					cmd = cmd + " -autosave 1";
			}
			else
				cmd = cmd + " -state_slot " + std::to_string(nextSlot) + " -state_file \"" + fileName + "\"";
		}
		else
		{
			if (racommands)
			{
				cmd = cmd + " -state_slot " + std::to_string(slot);

				// Run game, and activate AutoSave to load it
				if (!fileName.empty())
					cmd = cmd + " -autosave 1";
			}
			else
				cmd = cmd + " -state_slot " + std::to_string(slot) + " -state_file \"" + fileName + "\"";
		}

	}

	return cmd;
}
}   // namespace OldStates
