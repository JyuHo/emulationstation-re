#include "romm/RommSaveLayout.h"

#include "FileData.h"
#include "Log.h"
#include "Paths.h"
#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace Romm
{
	// Saves named after the rom, by emulator (states: es_savestates.cfg)
	struct SaveRule
	{
		const char* emulator;
		const char* folder;                    // under the saves path
		std::vector<std::string> extensions;   // <rom stem><ext>
		bool folderSave;                       // <folder>/<rom stem>/
	};

	static const std::vector<SaveRule>& saveRules()
	{
		static const std::vector<SaveRule> rules = {
			// RetroArch: /userdata/saves/<system>
			{ "libretro", "{{system}}", { ".srm", ".sav", ".rtc", ".dsv", ".eep", ".sra", ".fla", ".mpk", ".mcr", ".brm", ".bkr", ".bcr" }, false },
			{ "retroarch", "{{system}}", { ".srm", ".sav", ".rtc", ".dsv", ".eep", ".sra", ".fla", ".mpk", ".mcr", ".brm", ".bkr", ".bcr" }, false },
			{ "melonds", "nds", { ".sav" }, false },
			{ "mame", "mame/nvram", {}, true },
		};

		return rules;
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

	bool writeBinaryFile(const std::string& path, const std::string& bytes)
	{
		std::string tmp = path + ".tmp";
		{
#if defined(_WIN32)
			std::ofstream file(Utils::String::convertToWideString(tmp), std::ios::binary | std::ios::trunc);
#else
			std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
#endif
			if (!file)
				return false;

			file.write(bytes.data(), (std::streamsize)bytes.size());
			if (!file)
				return false;
		}

		return Utils::FileSystem::renameFile(tmp, path, true) && Utils::FileSystem::exists(path);
	}

	std::string LocalSaveUnit::fingerprint() const
	{
		std::string text = "save:" + saveHash;
		for (auto& state : states)
			text += "|" + state.first + ":" + state.second.hash;

		return MD5(text).hexdigest();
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

		for (auto& rule : saveRules())
		{
			if (layout.emulator != rule.emulator)
				continue;

			layout.saveDir = Utils::FileSystem::combine(savesPath, Utils::String::replace(rule.folder, "{{system}}", system->getName()));
			layout.saveStem = Utils::FileSystem::getStem(path);
			layout.saveExtensions = rule.extensions;
			layout.saveIsFolder = rule.folderSave;
			break;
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
		int n = Utils::String::toInteger(slot);
		std::string text = Utils::String::replace(pattern, "{{romfilename}}", romName);
		text = Utils::String::replace(text, "{{slot}}", n == 0 ? "" : std::to_string(n));
		text = Utils::String::replace(text, "{{slot0}}", std::to_string(n));
		text = Utils::String::replace(text, "{{slot00}}", Utils::String::padLeft(std::to_string(n), 2, '0'));
		text = Utils::String::replace(text, "{{slot2d}}", Utils::String::padLeft(std::to_string(n), 2, '0'));
		return text;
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
		// Batocera's renamed cores (other builds such as genesisplusgx-wide keep their name)
		static const std::map<std::string, std::string> renamed = {
			{ "genesisplusgx", "genesis_plus_gx" },
			{ "mupen64plus-next", "mupen64plus_next" },
			{ "pce", "mednafen_pce" },
			{ "pce_fast", "mednafen_pce_fast" },
			{ "pcfx", "mednafen_pcfx" },
			{ "vb", "mednafen_vb" },
			{ "beetle-saturn", "mednafen_saturn_hw" },
			{ "mame078plus", "mame2003_plus" },
			{ "imame4all", "mame2000" },
			{ "fbalpha", "fbalpha2012" },
			{ "pocketsnes", "snes9x2002" },
			{ "snes9x_next", "snes9x2010" },
			{ "vba-m", "vbam" },
			{ "bsnes_hd", "bsnes_hd_beta" },
		};

		auto it = renamed.find(core);
		return it == renamed.cend() ? core : it->second;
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
