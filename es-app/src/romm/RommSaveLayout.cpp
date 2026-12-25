#include "romm/RommSaveLayout.h"

#include "FileData.h"
#include "Paths.h"
#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"
#include "utils/md5.h"

#include <fstream>
#include <sstream>

namespace Romm
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	// The names of the saves and of the states are in Rust: rust/es-utils/src/romm_saves.rs. Saves are named after the
	// rom, by emulator (states: es_savestates.cfg).
	static void setRule(void* out, const EsRommSaveRule* rule) noexcept
	{
		auto& layout = *static_cast<SaveLayout*>(out);
		layout.saveDir = text(rule->folder);
		layout.saveExtensions = Utils::RustText::texts(rule->extensions);
		layout.saveIsFolder = rule->isFolder;
	}

	// Utils::FileSystem reads text mode on Windows and drops a BOM
	std::string readBinaryFile(const std::string& path)
	{
#if defined(_WIN32)
		std::ifstream file(Utils::String::convertToWideString(path), std::ios::binary);
#else
		std::ifstream file(path, std::ios::binary);
#endif
		std::ostringstream data;
		data << file.rdbuf();
		return data.str();
	}

	std::string LocalSaveUnit::fingerprint() const
	{
		std::string content = "save:" + saveHash;
		for (auto& state : states)
			content += "|" + state.first + ":" + state.second.hash;

		return MD5(content).hexdigest();
	}

	SaveLayout RommSaveLayout::forGame(FileData* game)
	{
		SaveLayout layout;

		if (game == nullptr || game->getType() != GAME)
			return layout;

		FileData* source = game->getSourceFileData();
		SystemData* system = source->getSystem();
		if (system == nullptr)
			return layout;

		layout.emulator = source->getEmulator();
		layout.core = source->getCore();
		layout.bankCore = layout.emulator == "libretro" && !layout.core.empty() ? libretroCoreName(layout.core) : layout.emulator;
		if (layout.emulator == "libretro" && layout.bankCore != layout.core)
			layout.bankAlias = layout.core;
		if (layout.bankCore.empty())
			return layout;

		const std::string path = source->getPath();
		const std::string savesPath = Paths::getSavesPath();

		es_romm_save_rule(view(layout.emulator), view(system->getName()), &layout, setRule);
		if (layout.hasSave())
		{
			layout.saveDir = Utils::FileSystem::combine(savesPath, layout.saveDir);
			layout.saveStem = Utils::FileSystem::getStem(path);
		}

		// es_savestates.cfg: this emulator and core, else the emulator
		std::shared_ptr<SaveStateConfig> states;
		for (auto& conf : SaveStateConfigFile::getSaveStateConfigs(system))
			if (conf->emulator == layout.emulator && conf->core == layout.core)
				states = conf;

		if (states == nullptr)
			for (auto& conf : SaveStateConfigFile::getSaveStateConfigs(system))
				if (conf->emulator == layout.emulator && states == nullptr)
					states = conf;

		if (states != nullptr && !states->file.empty())
		{
			layout.states = states;
			layout.statesDir = states->getDirectory(system);
			layout.statesRomName = states->nofileextension ? Utils::FileSystem::getStem(path) : Utils::FileSystem::getFileName(path);
		}

		layout.valid = layout.hasSave() || layout.hasStates();
		return layout;
	}

	static std::string slotText(const std::string& pattern, const std::string& romName, const std::string& slot)
	{
		std::string name;
		es_romm_state_name(view(pattern), view(romName), view(slot), &name, append);
		return name;
	}

	std::string RommSaveLayout::stateFile(const SaveLayout& layout, const std::string& slot)
	{
		if (!layout.hasStates())
			return "";

		std::string name = slot == "auto" ? slotText(layout.states->autosave_file, layout.statesRomName, "0") : slotText(layout.states->file, layout.statesRomName, slot);
		return name.empty() ? "" : Utils::FileSystem::combine(layout.statesDir, name);
	}

	std::string RommSaveLayout::libretroCoreName(const std::string& core)
	{
		return text(es_romm_core_name(view(core)));
	}

	std::string RommSaveLayout::stateScreenshot(const SaveLayout& layout, const std::string& slot)
	{
		if (!layout.hasStates())
			return "";

		std::string pattern = slot == "auto" ? layout.states->autosave_image : layout.states->image;
		if (pattern.empty())
			return stateFile(layout, slot) + ".png";

		return Utils::FileSystem::combine(layout.statesDir, slotText(pattern, layout.statesRomName, slot));
	}

}   // namespace Romm
