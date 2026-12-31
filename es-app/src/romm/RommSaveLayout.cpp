#include "romm/RommSaveLayout.h"

#include "FileData.h"
#include "Paths.h"
#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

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
		std::ifstream file(path, std::ios::binary);
		std::ostringstream data;
		data << file.rdbuf();
		return data.str();
	}

	std::string LocalSaveUnit::fingerprint() const
	{
		std::vector<std::string> slots;
		std::vector<std::string> hashes;
		slots.reserve(states.size());
		hashes.reserve(states.size());
		for (const auto& state : states)
		{
			slots.push_back(state.first);
			hashes.push_back(state.second.hash);
		}
		const auto slotViews = Utils::RustText::views(slots);
		const auto hashViews = Utils::RustText::views(hashes);
		std::string out;
		es_romm_save_fingerprint(view(saveHash), { slotViews.data(), slotViews.size() }, { hashViews.data(), hashViews.size() }, &out, append);
		return out;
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
		const auto configs = SaveStateConfigFile::getSaveStateConfigs(system);
		std::vector<std::string> emulators;
		std::vector<std::string> cores;
		emulators.reserve(configs.size());
		cores.reserve(configs.size());
		for (const auto& conf : configs)
		{
			emulators.push_back(conf->emulator);
			cores.push_back(conf->core);
		}
		const auto emulatorViews = Utils::RustText::views(emulators);
		const auto coreViews = Utils::RustText::views(cores);
		const size_t index = es_romm_state_config_index(view(layout.emulator), view(layout.core), configs.size(),
		    { emulatorViews.data(), emulatorViews.size() }, { coreViews.data(), coreViews.size() });
		std::shared_ptr<SaveStateConfig> states = index < configs.size() ? configs[index] : nullptr;

		if (states != nullptr && !states->file.empty())
		{
			layout.states = states;
			layout.statesDir = states->getDirectory(system);
			layout.statesRomName = states->nofileextension ? Utils::FileSystem::getStem(path) : Utils::FileSystem::getFileName(path);
		}

		layout.valid = layout.hasSave() || layout.hasStates();
		return layout;
	}

	std::string RommSaveLayout::stateFile(const SaveLayout& layout, const std::string& slot)
	{
		if (!layout.hasStates())
			return "";

		std::string name;
		es_romm_state_file(view(layout.statesDir), view(layout.states->file), view(layout.states->autosave_file),
		    view(layout.statesRomName), view(slot), &name, append);
		return name;
	}

	std::string RommSaveLayout::libretroCoreName(const std::string& core)
	{
		return text(es_romm_core_name(view(core)));
	}

	std::string RommSaveLayout::stateScreenshot(const SaveLayout& layout, const std::string& slot)
	{
		if (!layout.hasStates())
			return "";

		std::string name;
		es_romm_state_screenshot(view(layout.statesDir), view(layout.states->image), view(layout.states->autosave_image),
		    view(layout.states->file), view(layout.states->autosave_file), view(layout.statesRomName), view(slot), &name, append);
		return name;
	}
}   // namespace Romm
