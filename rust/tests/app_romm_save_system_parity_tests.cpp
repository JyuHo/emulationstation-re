// Compares the rules of the local saves of RomM, the settings of systems, the collections, the pads of the system API
// and the lights with the C++ code they replaced, on made-up data. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_api_system.h"
#include "es_rust_collection_systems.h"
#include "es_rust_led.h"
#include "es_rust_random_playlist.h"
#include "es_rust_romm_save_local.h"
#include "es_rust_system_settings.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937_64 generator(20270101);

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 30)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	size_t below(size_t count)
	{
		return static_cast<size_t>(generator() % count);
	}

	const std::string& pick(const std::vector<std::string>& values)
	{
		return values[below(values.size())];
	}

	std::string join(const std::vector<std::string>& values, const std::string& separator = ",")
	{
		std::string result;
		for (const std::string& value : values)
			result += (result.empty() ? "" : separator) + value;
		return result;
	}

	std::string upper(std::string text)
	{
		for (char& byte : text)
			if (byte >= 'a' && byte <= 'z')
				byte = static_cast<char>(byte - 'a' + 'A');
		return text;
	}

	std::string lower(std::string text)
	{
		for (char& byte : text)
			if (byte >= 'A' && byte <= 'Z')
				byte = static_cast<char>(byte - 'A' + 'a');
		return text;
	}

	std::string fileNameOf(const std::string& path)
	{
		return text(es_path_file_name(view(path)));
	}

	std::string stemOf(const std::string& path)
	{
		return text(es_path_stem(view(path)));
	}

	std::string joinedPath(const std::string& folder, const std::string& name)
	{
		std::string result;
		es_path_combine(view(folder), view(name), &result, append);
		return result;
	}

	std::string md5HexFile(const std::string& path)
	{
		uint8_t digest[16];
		if (!es_md5_file(reinterpret_cast<const uint8_t*>(path.data()), path.size(), digest))
			return "";
		const char* digits = "0123456789abcdef";
		std::string result;
		for (uint8_t byte : digest)
		{
			result += digits[byte >> 4];
			result += digits[byte & 15];
		}
		return result;
	}

	std::string randomText(size_t size, const std::string& alphabet)
	{
		std::string out;
		for (size_t i = 0; i < size; ++i)
			out += alphabet[below(alphabet.size())];
		return out;
	}

	// --- RomM saves: the C++ code that the Rust rules replaced ---

	std::string oldCoreName(const std::string& core)
	{
		static const std::map<std::string, std::string> names = {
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
		auto found = names.find(core);
		return found == names.end() ? core : found->second;
	}

	struct OldBanks
	{
		std::string bankCore;
		std::string bankAlias;
	};

	OldBanks oldBanks(const std::string& emulator, const std::string& core)
	{
		OldBanks result;
		result.bankCore = emulator == "libretro" && !core.empty() ? oldCoreName(core) : emulator;
		if (emulator == "libretro" && result.bankCore != core)
			result.bankAlias = core;
		return result;
	}

	bool oldForeign(const std::string& name)
	{
		return name.find(".sync-conflict-") != std::string::npos || (name.size() >= 4 && name.compare(name.size() - 4, 4, ".tmp") == 0) ||
		    (name.size() >= 10 && name.compare(name.size() - 10, 10, ".romm-part") == 0);
	}

	struct LocalFileInput
	{
		std::string path;
		bool isFolder;
		bool isFile;
		uint64_t size;
	};

	std::vector<std::string> oldLocalFiles(bool isFolderSave, const std::vector<LocalFileInput>& entries)
	{
		std::vector<std::string> files;
		for (const LocalFileInput& entry : entries)
		{
			if (isFolderSave)
			{
				if (!entry.isFolder && !oldForeign(fileNameOf(entry.path)))
					files.push_back(entry.path);
			}
			else if (entry.isFile && entry.size > 0)
				files.push_back(entry.path);
		}
		std::sort(files.begin(), files.end());
		return files;
	}

	std::vector<std::string> newLocalFiles(bool isFolderSave, const std::vector<LocalFileInput>& entries)
	{
		std::vector<EsRommSaveLocalFile> data;
		for (const LocalFileInput& entry : entries)
			data.push_back({ view(entry.path), entry.isFolder, entry.isFile, entry.size });
		std::vector<std::string> files;
		es_romm_save_local_files(isFolderSave, data.data(), data.size(), &files, addItem);
		return files;
	}

	std::string oldLocalHash(const std::string& saveDir, const std::string& saveStem, bool isFolder, const std::vector<std::string>& files)
	{
		if (files.empty())
			return "";
		if (files.size() == 1 && !isFolder)
			return md5HexFile(files[0]);
		std::string root = isFolder ? joinedPath(saveDir, saveStem) : saveDir;
		std::vector<EsText> fileViews;
		for (const std::string& file : files)
			fileViews.push_back(view(file));
		std::vector<std::pair<std::string, std::string>> members;
		es_romm_save_members(view(root), { fileViews.data(), fileViews.size() }, &members,
		    [](void* out, EsText name, EsText path) noexcept
		    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(name), text(path)); });
		std::vector<EsText> names;
		std::vector<EsText> paths;
		for (const auto& member : members)
		{
			names.push_back(view(member.first));
			paths.push_back(view(member.second));
		}
		std::string hash;
		es_romm_save_zip_hash({ names.data(), names.size() }, { paths.data(), paths.size() }, &hash, append);
		return hash;
	}

	std::string newLocalHash(const std::string& saveDir, const std::string& saveStem, bool isFolder, const std::vector<std::string>& files)
	{
		std::vector<EsText> fileViews;
		for (const std::string& file : files)
			fileViews.push_back(view(file));
		std::string hash;
		es_romm_save_local_hash(view(saveDir), view(saveStem), isFolder, { fileViews.data(), fileViews.size() }, &hash, append);
		return hash;
	}

	struct StatePattern
	{
		std::string rom = "Game";
		std::string directory;
		std::string image = "";
		std::string autoImage = "";
		std::string file = "{{romfilename}}.state{{slot}}";
		std::string autoFile = "{{romfilename}}.auto";
	};

	struct StateInput
	{
		std::string path;
		bool hidden;
		bool directory;
	};

	bool refMatchSlot(const std::string& fileName, std::string& rom, int& slot)
	{
		const std::string prefix = "Game.state";
		if (!fileName.starts_with(prefix) || fileName.size() == prefix.size())
			return false;
		std::string digits = fileName.substr(prefix.size());
		for (char byte : digits)
			if (byte < '0' || byte > '9')
				return false;
		rom = "Game";
		slot = es_text_to_integer(view(digits));
		return true;
	}

	bool refMatchAuto(const std::string& fileName, std::string& rom)
	{
		if (fileName != "Game.auto")
			return false;
		rom = "Game";
		return true;
	}

	bool refMatchSlotOther(const std::string& fileName, std::string& rom, int& slot)
	{
		if (!fileName.starts_with("Other.state") || fileName.size() == std::strlen("Other.state"))
			return false;
		std::string digits = fileName.substr(std::string("Other.state").size());
		for (char byte : digits)
			if (byte < '0' || byte > '9')
				return false;
		rom = "Other";
		slot = es_text_to_integer(view(digits));
		return true;
	}

	bool oldMatchSlot(void* /*context*/, EsText fileName, int32_t* slot, void* out, EsAppend write) noexcept
	{
		std::string rom;
		int found = -1;
		const std::string name = text(fileName);
		if (!refMatchSlot(name, rom, found) && !refMatchSlotOther(name, rom, found))
			return false;
		*slot = found;
		write(out, reinterpret_cast<const uint8_t*>(rom.data()), rom.size());
		return true;
	}

	bool oldMatchAuto(void* /*context*/, EsText fileName, void* out, EsAppend write) noexcept
	{
		std::string rom;
		if (!refMatchAuto(text(fileName), rom))
			return false;
		write(out, reinterpret_cast<const uint8_t*>(rom.data()), rom.size());
		return true;
	}

	uint64_t oldFileSize(void* /*context*/, EsText path) noexcept
	{
		std::error_code error;
		const auto size = std::filesystem::file_size(text(path), error);
		return error ? 0 : size;
	}

	bool oldExists(void* /*context*/, EsText path) noexcept
	{
		std::error_code error;
		return std::filesystem::exists(text(path), error);
	}

	struct LocalStateResult
	{
		std::string slot;
		std::string path;
		std::string screenshot;
		std::string hash;
	};

	std::vector<LocalStateResult> oldLocalStates(const StatePattern& pattern, const std::vector<StateInput>& entries)
	{
		std::vector<LocalStateResult> states;
		for (const StateInput& entry : entries)
		{
			if (entry.hidden || entry.directory)
				continue;
			const std::string fileName = fileNameOf(entry.path);
			if (oldForeign(fileName))
				continue;
			std::string rom;
			int slot = -1;
			std::string slotName;
			if (refMatchSlot(fileName, rom, slot) || refMatchSlotOther(fileName, rom, slot))
				slotName = std::to_string(slot);
			else if (refMatchAuto(fileName, rom))
				slotName = "auto";
			else
				continue;
			if (rom != pattern.rom || oldFileSize(nullptr, view(entry.path)) <= 0)
				continue;
			LocalStateResult state;
			state.slot = slotName;
			state.path = entry.path;
			state.hash = md5HexFile(entry.path);
			std::string screenshot;
			es_romm_state_screenshot(view(pattern.directory), view(pattern.image), view(pattern.autoImage), view(pattern.file), view(pattern.autoFile),
			    view(pattern.rom), view(slotName), &screenshot, append);
			if (oldExists(nullptr, view(screenshot)))
				state.screenshot = screenshot;
			else if (oldExists(nullptr, view(entry.path + ".png")))
				state.screenshot = entry.path + ".png";
			states.push_back(state);
		}
		return states;
	}

	std::vector<LocalStateResult> newLocalStates(const StatePattern& pattern, const std::vector<StateInput>& entries)
	{
		std::vector<EsRommSaveStateEntry> data;
		for (const StateInput& entry : entries)
			data.push_back({ view(entry.path), entry.hidden, entry.directory });
		const EsRommSaveStatePatterns patterns = { view(pattern.directory), view(pattern.image), view(pattern.autoImage), view(pattern.file),
			view(pattern.autoFile), view(pattern.rom) };
		const EsRommSaveStateHost host = { nullptr, oldMatchSlot, oldMatchAuto, oldFileSize, oldExists };
		std::vector<LocalStateResult> states;
		es_romm_save_local_states(&patterns, data.data(), data.size(), &host, &states,
		    [](void* out, const EsRommLocalState* state) noexcept
		    { static_cast<std::vector<LocalStateResult>*>(out)->push_back(
			      { text(state->slot), text(state->path), text(state->screenshot), text(state->hash) }); });
		return states;
	}

	void testRommSaves(const std::filesystem::path& folder)
	{
		std::vector<std::string> emulators = { "libretro", "retroarch", "melonds", "duckstation", "", "libretro " };
		std::vector<std::string> cores = { "genesisplusgx", "snes9x", "mupen64plus-next", "bsnes_hd", "", "other" };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string emulator = pick(emulators);
			const std::string core = pick(cores);
			const OldBanks expected = oldBanks(emulator, core);
			CHECK(text(es_romm_save_bank_core(view(emulator), view(core))) == expected.bankCore, emulator + " " + core);
			CHECK(text(es_romm_save_bank_alias(view(emulator), view(core))) == expected.bankAlias, emulator + " " + core);
			CHECK(text(es_romm_save_emulator_of(view(emulator), view(expected.bankCore))) == (expected.bankCore.empty() ? emulator : expected.bankCore),
			    emulator + " " + core);
		}

		for (int i = 0; i < 1000; ++i)
		{
			const std::string path = pick({ "/Games/Game.zip", "/Games/Game.state1", "Game", "/a/b.c.d", "/x/", "" });
			CHECK(text(es_romm_state_rom_name(false, view(path))) == fileNameOf(path), path);
			CHECK(text(es_romm_state_rom_name(true, view(path))) == stemOf(path), path);
		}

		// Files of a local save
		std::vector<std::string> names = { "a.srm", "b.srm", "Game.tmp", "Game.sync-conflict-1", "Game.romm-part", ".hidden", "é.sav", "A.SRM", "" };
		std::vector<std::string> directories = { "/save/Game", "/save" };
		for (int i = 0; i < 4000; ++i)
		{
			const bool isFolderSave = below(2) == 0;
			std::vector<LocalFileInput> entries;
			const size_t count = below(7);
			for (size_t j = 0; j < count; ++j)
			{
				const std::string name = pick(names);
				const std::string path = pick(directories) + "/" + name;
				const bool isFolder = below(4) == 0;
				const bool isFile = !isFolder && below(3) != 0;
				const uint64_t size = below(5) == 0 ? 0 : 1 + below(900);
				entries.push_back({ path, isFolder, isFile, size });
			}
			const std::vector<std::string> old = oldLocalFiles(isFolderSave, entries);
			const std::vector<std::string> now = newLocalFiles(isFolderSave, entries);
			CHECK(old == now, join(old) + " vs " + join(now));
		}

		// Hash of the files
		std::filesystem::create_directories(folder / "save" / "Game");
		for (int i = 0; i < 30; ++i)
		{
			std::string content = randomText(below(200), "abcXYZ0123\0");
			content.resize(randomText(below(60), "abcdef").size() + 1);
			std::ofstream(folder / "save" / "Game" / ("f" + std::to_string(i)), std::ios::binary).write(content.data(), content.size());
		}
		std::ofstream(folder / "save" / "single.srm", std::ios::binary) << "single save";
		for (int i = 0; i < 500; ++i)
		{
			std::vector<std::string> files;
			if (below(5) != 0)
				files.push_back((folder / "save" / "single.srm").string());
			if (below(2) == 0)
				files.push_back((folder / "save" / "Game" / ("f" + std::to_string(below(30)))).string());
			if (below(3) == 0)
				files.push_back((folder / "save" / "missing").string());
			const bool isFolder = below(2) == 0;
			const std::string dir = (folder / "save").string();
			const std::string old = oldLocalHash(dir, "Game", isFolder, files);
			const std::string now = newLocalHash(dir, "Game", isFolder, files);
			CHECK(old == now, dir + " " + join(files));
		}

		// States and screenshots
		const std::filesystem::path states = folder / "states";
		std::filesystem::create_directories(states);
		std::vector<std::string> fileNames = { "Game.state1", "Game.state2", "Game.state3", "Game.auto", "Other.state1", "Game.sync-conflict-1.state2",
			"Game.statex", "Game.bin" };
		for (const std::string& name : fileNames)
		{
			const std::filesystem::path path = states / name;
			if (below(2) == 0)
				std::ofstream(path, std::ios::binary) << name;
			if (below(2) == 0)
				std::ofstream(states / (name + ".png"), std::ios::binary) << "png";
		}
		std::filesystem::create_directories(states / "subdir");
		for (int i = 0; i < 1500; ++i)
		{
			StatePattern pattern;
			pattern.directory = states.string();
			pattern.image = pick({ "", "{{romfilename}}.{{slot0}}.png", "{{romfilename}}.{{slot2d}}.state.png" });
			pattern.autoImage = pick({ "", "{{romfilename}}.auto.png" });
			pattern.file = pick({ "{{romfilename}}.state{{slot}}", "{{romfilename}}.s{{slot}}" });
			pattern.autoFile = "{{romfilename}}.auto";
			std::vector<StateInput> entries;
			const size_t count = below(7);
			for (size_t j = 0; j < count; ++j)
			{
				const std::string name = pick(fileNames);
				const std::filesystem::path path = states / name;
				entries.push_back({ path.string(), below(4) == 0, below(8) == 0 });
			}
			if (below(2) == 0)
				entries.push_back({ (states / "subdir").string(), false, true });
			const auto old = oldLocalStates(pattern, entries);
			const auto now = newLocalStates(pattern, entries);
			const auto describe = [](const std::vector<LocalStateResult>& list)
			{
				std::string out;
				for (const auto& item : list)
					out += item.slot + "|" + item.path + "|" + item.screenshot + "|" + item.hash + "\n";
				return out;
			};
			CHECK(describe(old) == describe(now), describe(old) + " vs " + describe(now));
		}

		// Batches, conflicts and eligibility
		CHECK(es_romm_save_max_roms() == 500, "500");
		for (int i = 0; i < 1000; ++i)
		{
			const size_t total = below(1500);
			const size_t first = below(2000);
			CHECK(es_romm_save_batch_end(total, first) == std::min(total, first + 500), std::to_string(total) + " " + std::to_string(first));
		}
		for (int i = 0; i < 2000; ++i)
		{
			int oldCount = 0;
			int current = 0;
			for (size_t chunk = below(6); chunk > 0; --chunk)
			{
				const int next = below(4) == 0 ? 0 : 1 + static_cast<int>(below(5));
				if (oldCount == 0 && next != 0)
					oldCount = next;
				else if (next != 0)
					oldCount += next;
				const uint8_t action = es_romm_save_conflict_merge(&current, next);
				if (action == 1)
					current = next;
				else if (action == 0)
					CHECK(next == 0, "nothing only when empty");
				else
					CHECK(action == 2 && next != 0, "added");
			}
			CHECK(current == oldCount, std::to_string(current) + " vs " + std::to_string(oldCount));
		}
		for (int mask = 0; mask < 16; ++mask)
		{
			const bool isGame = mask & 1;
			const bool hasSource = mask & 2;
			const bool isRemote = mask & 4;
			const int romId = (mask & 8) ? 3 : 0;
			CHECK(es_romm_save_can_prepare_source(isGame, hasSource, isRemote, romId) == (isGame && hasSource && !isRemote && romId > 0),
			    std::to_string(mask));
		}
		CHECK(es_romm_save_layout_valid(true, false) && es_romm_save_layout_valid(false, true) && !es_romm_save_layout_valid(false, false), "layout");
		CHECK(es_romm_save_sync_enabled(true, true) && !es_romm_save_sync_enabled(true, false) && !es_romm_save_sync_enabled(false, true), "sync");
	}

	// --- Settings of the systems ---

	bool oldBoolSetting(bool global, const std::string& scoped)
	{
		if (scoped == "1")
			return true;
		if (scoped == "0")
			return false;
		return global;
	}

	std::string oldGridSetting(const std::string& grid)
	{
		std::string result;
		size_t at = 0;
		while (at < grid.size())
		{
			if (grid.compare(at, 7, ".000000") == 0)
				at += 7;
			else
				result += grid[at++];
		}
		std::string zeroed;
		at = 0;
		while (at < result.size())
		{
			if (result.compare(at, 3, "0 0") == 0)
				at += 3;
			else
				zeroed += result[at++];
		}
		return zeroed;
	}

	struct OldViewChange
	{
		bool changed = false;
		std::string mode;
		std::string defaultView;
		std::string gridSize;
	};

	struct NewViewChange
	{
		bool changed = false;
		std::string mode;
		std::string defaultView;
		std::string gridSize;
	};

	void readViewChange(void* out, const EsSystemViewModeChange* change) noexcept
	{
		auto& result = *static_cast<NewViewChange*>(out);
		result.changed = change->changed;
		result.mode = text(change->mode);
		result.defaultView = text(change->defaultView);
		result.gridSize = text(change->gridSize);
	}

	OldViewChange oldViewChange(const std::string& currentMode, const std::string& requestedMode, float currentX, float currentY, float requestedX,
	    float requestedY, const std::string& gridText)
	{
		OldViewChange result;
		result.mode = requestedMode == "automatic" ? "" : requestedMode;
		result.changed = !(currentMode == result.mode && currentX == requestedX && currentY == requestedY);
		result.defaultView = result.mode == "automatic" ? "" : result.mode;
		result.gridSize = oldGridSetting(gridText);
		return result;
	}

	void testSystemSettings()
	{
		const std::vector<std::string> words = { "", "snes", "nes", "retropie", "retrobat", "favorites", "recent", "auto", "1", "0", "yes", "-2", " 7", "12x", "été" };
		for (int i = 0; i < 5000; ++i)
		{
			const std::string system = pick(words);
			const std::string setting = pick({ "sort", "defaultView", "gridSize", "FavoritesFirst", "IndexDirectoryDepth", "ShowFilenames" });
			std::string key;
			es_system_setting_key(view(system), view(setting), &key, append);
			CHECK(key == system + "." + setting, system + " " + setting);

			const bool hasGroup = below(2) == 0;
			const std::string group = pick(words);
			std::string shownKey;
			es_system_show_filenames_key(hasGroup, view(group), view(system), &shownKey, append);
			CHECK(shownKey == (hasGroup ? group : system) + ".ShowFilenames", group + " " + system);

			const bool global = below(2) == 0;
			const std::string scoped = pick({ "", "0", "1", "yes", "auto" });
			const bool oldFavorites = system != "favorites" && system != "recent" && oldBoolSetting(global, scoped);
			CHECK(es_system_show_favorites_first(view(system), global, view(scoped)) == oldFavorites, system + " " + scoped);
			CHECK(es_system_is_game_system(view(system)) == (system != "retropie" && system != "retrobat"), system);

			const int globalDepth = static_cast<int>(below(12)) - 3;
			int oldDepth = globalDepth;
			if (!scoped.empty() && scoped != "auto")
				oldDepth = es_text_to_integer(view(scoped));
			oldDepth = oldDepth > 0 ? oldDepth : 0;
			CHECK(es_system_index_directory_depth(globalDepth, view(scoped)) == oldDepth, std::to_string(globalDepth) + " " + scoped);
		}

		for (int i = 0; i < 3000; ++i)
		{
			const std::string currentMode = pick({ "", "automatic", "detailed", "basic" });
			const std::string requestedMode = pick({ "", "automatic", "detailed", "basic", "grid" });
			const float currentX = static_cast<float>(below(4)) * 320.0f;
			const float currentY = static_cast<float>(below(4)) * 200.0f;
			const float requestedX = static_cast<float>(below(4)) * 320.0f;
			const float requestedY = static_cast<float>(below(4)) * 200.0f;
			const std::string gridText = pick({ "0.000000 0.000000", "640.000000 480.000000", "320 200", "0 0", "1280.000000 0.000000", "640 480" });
			const OldViewChange old = oldViewChange(currentMode, requestedMode, currentX, currentY, requestedX, requestedY, gridText);
			NewViewChange now;
			es_system_view_mode_change(view(currentMode), view(requestedMode), currentX, currentY, requestedX, requestedY, view(gridText), &now, readViewChange);
			CHECK(old.changed == now.changed, currentMode + " " + requestedMode);
			CHECK(old.mode == now.mode, currentMode + " " + requestedMode);
			CHECK(old.defaultView == now.defaultView, currentMode + " " + requestedMode);
			CHECK(old.gridSize == now.gridSize, gridText);
		}

		for (int i = 0; i < 1000; ++i)
		{
			const std::string cached = pick({ "", "--empty--", "a.png", "video.mp4" });
			const std::string item = pick({ "", "a.png", "--empty--" });
			CHECK(es_random_playlist_cache_needs(view(cached)) == cached.empty(), cached);
			CHECK(text(es_random_playlist_cache_store(view(item))) == (item.empty() ? "--empty--" : item), item);
			CHECK(text(es_random_playlist_cache_value(view(cached))) == (cached == "--empty--" ? "" : cached), cached);
		}
	}

	// --- Collections ---

	struct OldDeclaration
	{
		int32_t kind;
		std::string name;
		std::string theme;
	};

	OldDeclaration oldGenreDeclaration(int32_t id, const std::string& shortName)
	{
		return { 10000 + id, "_" + shortName, "auto-" + shortName };
	}

	OldDeclaration oldArcadeDeclaration(uint16_t number, const std::string& shortName)
	{
		return { 1000 + number, "z" + shortName, shortName };
	}

	void readDeclaration(void* out, const EsCollectionDeclaration* decl) noexcept
	{
		auto& result = *static_cast<OldDeclaration*>(out);
		result.kind = decl->type;
		result.name = text(decl->name);
		result.theme = text(decl->themeFolder);
	}

	std::string oldDescription(const std::string& format, int count, const std::string& games)
	{
		char buffer[1024];
		std::snprintf(buffer, sizeof(buffer), format.c_str(), count, games.c_str());
		return std::string(buffer);
	}

	void testCollections()
	{
		const std::vector<std::string> shortNames = { "", "platform", "beat'em up", "é", "a/long/name", "action" };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string shortName = pick(shortNames);
			const int32_t id = static_cast<int32_t>(below(1000));
			const OldDeclaration genre = oldGenreDeclaration(id, shortName);
			OldDeclaration genreNow{};
			es_collection_genre_declaration(id, view(shortName), &genreNow, readDeclaration);
			CHECK(genre.kind == genreNow.kind && genre.name == genreNow.name && genre.theme == genreNow.theme, shortName);

			const uint16_t number = static_cast<uint16_t>(below(65535));
			const OldDeclaration arcade = oldArcadeDeclaration(number, shortName);
			OldDeclaration arcadeNow{};
			es_collection_arcade_declaration(number, view(shortName), &arcadeNow, readDeclaration);
			CHECK(arcade.kind == arcadeNow.kind && arcade.name == arcadeNow.name && arcade.theme == arcadeNow.theme, shortName + " " + std::to_string(number));
		}

		const std::vector<std::string> formats = { "This collection contains %i game: %s", "This collection contains %i games, including: %s", "100%% %i: %s", "simple",
			"%d games: %s", "%i", "", "prefix %i %s suffix" };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string format = pick(formats);
			const int count = static_cast<int>(below(1000)) - 5;
			const std::string games = randomText(below(100), "abc\n- 0\xc3\xa9");
			std::string formatted;
			es_collection_description(view(format), count, view(games), &formatted, append);
			const std::string expected = oldDescription(format, count, games);
			CHECK(formatted == expected, format + " " + std::to_string(count));
		}
		CHECK(es_collection_summary_count() == 4, "summary count");

		const std::vector<std::string> folders = { "auto-all", "auto-favorites", "custom-collections", "Mine", "é", "" };
		for (int i = 0; i < 1000; ++i)
		{
			std::vector<EsCollectionThemeDecl> decls;
			std::vector<std::pair<bool, std::string>> oldDecls;
			const size_t count = below(7);
			for (size_t j = 0; j < count; ++j)
			{
				const bool isCustom = below(2) == 0;
				const std::string& folder = pick(folders);
				oldDecls.emplace_back(isCustom, folder);
				decls.push_back({ isCustom, view(folder) });
			}
			for (int mode = -1; mode <= 1; ++mode)
			{
				std::vector<std::string> old;
				for (const auto& decl : oldDecls)
					if (mode == -1 || (mode == 1) == decl.first)
						old.push_back(decl.second);
				std::vector<std::string> now;
				es_collection_theme_folders(decls.data(), decls.size(), mode, &now, addItem);
				CHECK(old == now, join(old) + " vs " + join(now));
			}
		}

		for (int i = 0; i < 1000; ++i)
		{
			std::vector<std::string> theme;
			std::vector<std::string> used;
			for (size_t j = below(8); j > 0; --j)
				theme.push_back(pick(folders));
			for (size_t j = below(6); j > 0; --j)
				used.push_back(pick(folders));
			std::vector<std::string> old;
			for (const std::string& name : theme)
				if (std::find(used.begin(), used.end(), name) == used.end())
					old.push_back(name);
			const std::vector<EsText> themeViews = Utils::RustText::views(theme);
			const std::vector<EsText> usedViews = Utils::RustText::views(used);
			std::vector<std::string> now;
			es_collection_unused_theme_folders({ themeViews.data(), themeViews.size() }, { usedViews.data(), usedViews.size() }, &now, addItem);
			CHECK(old == now, join(theme) + " / " + join(used));

			const std::string wanted = pick(folders);
			const std::vector<EsText> folderViews = Utils::RustText::views(theme);
			CHECK(es_collection_theme_folder_exists({ folderViews.data(), folderViews.size() }, view(wanted)) ==
			        (std::find(theme.begin(), theme.end(), wanted) != theme.end()),
			    wanted);
		}
	}

	// --- Pads of the API ---

	void testPads()
	{
		std::mt19937_64 local(77);
		const std::vector<std::string> values = { "", "abc", " 12", "12x", "-3", "99999999999", "é" };
		for (int i = 0; i < 1000; ++i)
		{
			std::string xml = "<pads>";
			for (size_t pad = below(5); pad > 0; --pad)
			{
				if (local() % 6 == 0)
				{
					xml += "<other a=\"" + values[local() % values.size()] + "\"/>";
					continue;
				}
				xml += "<pad";
				for (const char* attribute : { "device", "id", "name", "battery", "status", "path" })
					if (local() % 2 == 0)
						xml += std::string(" ") + attribute + "=\"" + values[local() % values.size()] + "\"";
				xml += "/>";
			}
			xml += "</pads>";

			EsXml* document = es_xml_new();
			std::string error;
			if (!es_xml_parse(document, view(xml), false, &error, append))
			{
				CHECK(false, xml + " " + error);
				es_xml_close(document);
				continue;
			}
			const uint32_t root = es_xml_child(document, 0, view("pads"));
			std::vector<std::string> expected;
			for (uint32_t node = es_xml_first_child(document, root); node != 0; node = es_xml_next(document, node))
			{
				if (text(es_xml_name(document, node)) != "pad")
					continue;
				std::string device;
				std::string name;
				std::string status;
				std::string path;
				int32_t id = 0;
				int32_t battery = 0;
				EsText value{};
				if (es_xml_attribute(document, node, view("device"), &value))
					device = text(value);
				if (es_xml_attribute(document, node, view("id"), &value))
					id = es_text_to_integer(value);
				if (es_xml_attribute(document, node, view("name"), &value))
					name = text(value);
				if (es_xml_attribute(document, node, view("battery"), &value))
					battery = es_text_to_integer(value);
				if (es_xml_attribute(document, node, view("status"), &value))
					status = text(value);
				if (es_xml_attribute(document, node, view("path"), &value))
					path = text(value);
				expected.push_back(device + "|" + std::to_string(id) + "|" + name + "|" + std::to_string(battery) + "|" + status + "|" + path);
			}

			std::vector<std::string> now;
			es_api_pads(document, root, &now,
			    [](void* out, const EsPadInfo* pad) noexcept
			    {
				    static_cast<std::vector<std::string>*>(out)->push_back(text(pad->device) + "|" + std::to_string(pad->id) + "|" + text(pad->name) + "|" +
				        std::to_string(pad->battery) + "|" + text(pad->status) + "|" + text(pad->path));
			    });
			CHECK(expected == now, xml);
			es_xml_close(document);
		}
		std::vector<std::string> none;
		es_api_pads(nullptr, 0, &none, [](void*, const EsPadInfo*) noexcept {});
		CHECK(none.empty(), "null document");
	}

	// --- Lights ---

	EsLight oldLightOf(const std::string& entry)
	{
		const auto has = [&entry](const char* part)
		{ return entry.find(part) != std::string::npos; };
		if (has("joystick-left"))
			return ES_LIGHT_RG_VITA_PRO;
		if (has("rgb:kbd_backlight"))
			return ES_LIGHT_CUBEXX;
		if (has("go_s:rgb:joystick_rings"))
			return ES_LIGHT_LEGION_GO_S;
		if (has("go:rgb:joystick_rings"))
			return ES_LIGHT_LEGION_GO;
		if (has("multicolor") || has(":rgb:joystick_rings") || has("rgb:l1"))
			return ES_LIGHT_COLOR;
		if (has("left_joystick"))
			return ES_LIGHT_MONOCHROME;
		return has("l:b1") ? ES_LIGHT_ADDRESSABLE : ES_LIGHT_OTHER;
	}

	struct LedContext
	{
		std::set<std::string> existing;
		std::vector<std::string> calls;
	};

	bool ledExists(void* context, EsText path) noexcept
	{
		auto& ledger = *static_cast<LedContext*>(context);
		const std::string name = text(path);
		ledger.calls.push_back(name);
		return ledger.existing.contains(name);
	}

	struct OldScan
	{
		uint8_t scan = 0;
		std::string name;
	};

	OldScan oldScan(EsLight light, const std::string& entry, const std::set<std::string>& existing)
	{
		switch (light)
		{
		case ES_LIGHT_RG_VITA_PRO:
			return { ES_LED_SCAN_RG_VITA_PRO, "rg_vita_pro" };
		case ES_LIGHT_CUBEXX:
			return { ES_LED_SCAN_CUBEXX, "cubexx" };
		case ES_LIGHT_LEGION_GO_S:
			return { ES_LED_SCAN_LEGION_GO_S, "legiongos" };
		case ES_LIGHT_LEGION_GO:
			return { ES_LED_SCAN_LEGION_GO, "legiongo" };
		case ES_LIGHT_COLOR:
		{
			const std::string path = entry + "/multi_intensity";
			return existing.contains(path) ? OldScan{ ES_LED_SCAN_UNIFIED, path } : OldScan{ ES_LED_SCAN_OTHER, "" };
		}
		case ES_LIGHT_MONOCHROME:
			return { ES_LED_SCAN_MONOCHROME, "monochrome" };
		case ES_LIGHT_ADDRESSABLE:
			return { ES_LED_SCAN_ADDRESSABLE, "" };
		default:
			return { ES_LED_SCAN_OTHER, "" };
		}
	}

	std::set<std::string> scriptModels()
	{
		return { "rg55g1", "rg_vita_pro", "cubexx", "legiongos", "legiongo" };
	}

	bool oldIsMonochrome(const std::string& name)
	{
		return name == "monochrome";
	}

	bool oldUsesScript(const std::string& name)
	{
		return scriptModels().contains(name);
	}

	bool oldRgbPair(const std::string& path)
	{
		return path.find("/rgb:l") != std::string::npos || path.find("/rgb:r") != std::string::npos;
	}

	uint8_t oldColourTarget(uint8_t driver, const std::string& name)
	{
		const bool unified = driver == 1;
		const bool addressable = driver == 2;
		if (!unified && !addressable)
			return ES_LED_COLOUR_NONE;
		if (addressable)
			return ES_LED_COLOUR_ADDRESSABLE;
		if (name.empty() || name == "notfound")
			return ES_LED_COLOUR_NONE;
		if (oldUsesScript(name))
			return ES_LED_COLOUR_SCRIPT;
		if (oldIsMonochrome(name))
			return ES_LED_COLOUR_MONOCHROME;
		if (name.find("rgb:l") != std::string::npos)
			return ES_LED_COLOUR_RGB_PAIRS;
		return ES_LED_COLOUR_FILE;
	}

	uint8_t oldReadPlan(uint8_t driver, const std::string& name)
	{
		if (driver == 2)
			return ES_LED_READ_SETTINGS;
		if (driver != 1)
			return ES_LED_READ_NONE;
		if (oldIsMonochrome(name))
			return ES_LED_READ_WHITE;
		if (oldUsesScript(name))
			return ES_LED_READ_SETTINGS;
		return ES_LED_READ_FILE;
	}

	uint8_t oldBrightnessTarget(const std::string& name, const std::string& path)
	{
		if (name == "rg55g1")
			return ES_LED_BRIGHTNESS_RG55G1;
		const std::set<std::string> config = { "cubexx", "rg_vita_pro", "legiongos", "legiongo" };
		if (config.contains(name))
			return ES_LED_BRIGHTNESS_CONFIG_COLOURS;
		if (path.find("rgb:l") != std::string::npos)
			return ES_LED_BRIGHTNESS_RGB_PAIRS;
		if (path.find("/l:") != std::string::npos || path.find("/r:") != std::string::npos)
			return ES_LED_BRIGHTNESS_ADDRESSABLE_CHANNELS;
		return ES_LED_BRIGHTNESS_FILE;
	}

	void testLeds()
	{
		const std::vector<std::string> names = { "", "rg55g1", "rg_vita_pro", "cubexx", "legiongos", "legiongo", "monochrome", "notfound",
			"/sys/class/leds/rgb:l1/multi_intensity", "other" };
		const std::vector<std::string> paths = { "/sys/class/leds/rgb:l1", "/sys/class/leds/rgb:r1", "/sys/class/leds/l:r1", "/sys/class/leds/r:g2",
			"/sys/class/leds/l:b1", "/sys/class/leds/input3::capslock", "/sys/class/leds/multicolor" };
		for (int i = 0; i < 4000; ++i)
		{
			const std::string name = pick(names);
			CHECK(es_led_is_monochrome(view(name)) == oldIsMonochrome(name), name);
			CHECK(es_led_uses_script_colours(view(name)) == oldUsesScript(name), name);
			const std::string path = pick(paths);
			CHECK(es_led_rgb_pair(view(path)) == oldRgbPair(path), path);
			const uint8_t driver = static_cast<uint8_t>(below(3));
			CHECK(es_led_colour_target(driver, view(name)) == oldColourTarget(driver, name), name);
			CHECK(es_led_read_plan(driver, view(name)) == oldReadPlan(driver, name), name);
			CHECK(es_led_brightness_target(view(name), view(path)) == oldBrightnessTarget(name, path), name + " " + path);

			int32_t color[3] = { static_cast<int32_t>(below(600)) - 100, static_cast<int32_t>(below(600)) - 100, static_cast<int32_t>(below(600)) - 100 };
			int32_t expected[3] = { std::clamp(color[0], 0, 255), std::clamp(color[1], 0, 255), std::clamp(color[2], 0, 255) };
			es_led_clamp_colour(&color);
			CHECK(std::equal(color, color + 3, expected), "clamp colour");
			CHECK(es_led_monochrome_power(color[0], color[1], color[2]) == ((color[0] > 0 || color[1] > 0 || color[2] > 0) ? 1 : 0), "power");

			const int32_t percent = static_cast<int32_t>(below(300)) - 50;
			CHECK(es_led_clamp_percent(percent) == std::clamp(percent, 0, 100), std::to_string(percent));
			const std::string setting = pick({ "", "42", "-3", " 7x", "abc", "150" });
			const int oldPercent = setting.empty() ? 100 : es_text_to_integer(view(setting));
			CHECK(es_led_setting_percent(view(setting)) == oldPercent, setting);
		}

		std::vector<std::string> mono;
		es_led_mono_node_paths(view("trigger"), &mono, addItem);
		CHECK(mono == std::vector<std::string>({ "/sys/class/leds/left_joystick/trigger", "/sys/class/leds/right_joystick/trigger", "/sys/class/leds/left_side/trigger", "/sys/class/leds/right_side/trigger" }),
		    "mono nodes");

		for (int i = 0; i < 3000; ++i)
		{
			const std::string entry = "/sys/class/leds/" + randomText(below(12), "ab:rgb_l1joystick-");
			const EsLight light = oldLightOf(entry);
			LedContext context;
			if (below(2) == 0)
				context.existing.insert(entry + "/multi_intensity");
			OldScan expected = oldScan(light, entry, context.existing);
			std::vector<std::string> oldCalls;
			if (light == ES_LIGHT_COLOR)
				oldCalls.push_back(entry + "/multi_intensity");
			std::string scannedName;
			const EsLedScan scan = es_led_scan(static_cast<uint8_t>(light), view(entry), &context, ledExists, &scannedName, append);
			CHECK(scan == expected.scan, entry);
			CHECK(scannedName == expected.name, entry + " " + scannedName);
			CHECK(context.calls == oldCalls, entry + " calls");
		}

		for (int mask = 0; mask < 4; ++mask)
		{
			const bool foundAddressable = mask & 1;
			const bool special = mask & 2;
			std::string name;
			CHECK(es_led_special(special, &name, append) == special, std::to_string(mask));
			CHECK(name == (special ? "rg55g1" : ""), name);
			std::string fallbackName;
			const uint8_t driver = es_led_fallback(foundAddressable, &fallbackName, append);
			CHECK(driver == (foundAddressable ? 2 : 0), std::to_string(mask));
			CHECK(fallbackName == (foundAddressable ? "" : "notfound"), fallbackName);
		}

		// Main brightness resolution and addressable files
		const std::vector<std::string> directories = { "/sys/class/leds/input3::capslock", "/sys/class/leds/l:r1", "/sys/class/leds/rgb:l1",
			"/sys/class/leds/multicolor", "/sys/class/leds/left_joystick" };
		for (int i = 0; i < 2000; ++i)
		{
			std::vector<std::string> chosen;
			for (size_t j = below(4); j > 0; --j)
				chosen.push_back(pick(directories));
			const bool hasRing = below(2) == 0;
			LedContext context;
			for (const std::string& directory : chosen)
			{
				if (below(2) == 0)
					context.existing.insert(directory + "/brightness");
				if (below(2) == 0)
					context.existing.insert(directory + "/max_brightness");
			}
			bool oldFound = false;
			std::string oldDirectory, oldBrightness, oldMax;
			std::vector<std::string> oldCalls;
			for (const std::string& directory : chosen)
			{
				if (!es_led_is_main(view(directory), hasRing))
					continue;
				const std::string brightness = directory + "/brightness";
				const std::string maximum = directory + "/max_brightness";
				oldCalls.push_back(brightness);
				if (context.existing.contains(brightness))
				{
					oldCalls.push_back(maximum);
					if (context.existing.contains(maximum))
					{
						oldFound = true;
						oldDirectory = directory;
						oldBrightness = brightness;
						oldMax = maximum;
						break;
					}
				}
			}
			struct Result
			{
				std::string directory;
				std::string brightness;
				std::string maximum;
			} result;
			const std::vector<EsText> views = Utils::RustText::views(chosen);
			const bool found = es_led_resolve_brightness({ views.data(), views.size() }, hasRing, &context, ledExists, &result,
			    [](void* out, const EsLedMainBrightness* main) noexcept
			    {
				    auto& target = *static_cast<Result*>(out);
				    target.directory = text(main->directory);
				    target.brightness = text(main->brightness);
				    target.maximum = text(main->maximum);
			    });
			CHECK(found == oldFound, "brightness found");
			CHECK(context.calls == oldCalls, join(context.calls) + " vs " + join(oldCalls));
			if (oldFound)
				CHECK(result.directory == oldDirectory && result.brightness == oldBrightness && result.maximum == oldMax, oldDirectory);
		}

		for (int i = 0; i < 2000; ++i)
		{
			const std::string path = pick(paths);
			const std::string old = oldRgbPair(path) ? path + "/brightness" : "";
			std::string now;
			const bool found = es_led_rgb_brightness_path(view(path), &now, append);
			CHECK(found == !old.empty(), path);
			CHECK(now == old, path);

			const std::vector<std::string> entries = { "/sys/class/leds/l:r1", "/sys/class/leds/l:g1", "/sys/class/leds/l:b1", "/sys/class/leds/r:r2",
				"/sys/class/leds/x:r:g", "/sys/class/leds/other" };
			std::vector<std::string> chosen;
			for (size_t j = below(5); j > 0; --j)
				chosen.push_back(pick(entries));
			std::vector<std::string> expected[3];
			for (const std::string& entry : chosen)
			{
				if (entry.find(":r") != std::string::npos)
					expected[0].push_back(entry + "/brightness");
				if (entry.find(":g") != std::string::npos)
					expected[1].push_back(entry + "/brightness");
				if (entry.find(":b") != std::string::npos)
					expected[2].push_back(entry + "/brightness");
			}
			std::vector<std::string> red, green, blue;
			const std::vector<EsText> entryViews = Utils::RustText::views(chosen);
			es_led_addressable_files({ entryViews.data(), entryViews.size() }, &red, &green, &blue, addItem);
			CHECK(red == expected[0] && green == expected[1] && blue == expected[2], join(chosen));
		}

		const std::vector<std::string> modes = { "rainbow", "chroma", "pulse", "static", "", "Rainbow" };
		for (const std::string& mode : modes)
		{
			const bool effect = mode == "rainbow" || mode == "chroma" || mode == "pulse";
			CHECK(es_api_led_mode_effect(view(mode)) == effect, mode);
			std::string command;
			const bool hasCommand = es_api_led_mode_command(view(mode), &command, append);
			CHECK(hasCommand == effect, mode);
			if (effect)
				CHECK(command == "batocera-led-handheld " + mode + " &", command);
		}
	}
}   // namespace

int main()
{
	const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("es-app-romm-save-system-" + std::to_string(getpid()));
	std::error_code error;
	std::filesystem::remove_all(folder, error);
	std::filesystem::create_directories(folder);

	testRommSaves(folder);
	testSystemSettings();
	testCollections();
	testPads();
	testLeds();

	std::filesystem::remove_all(folder, error);

	if (failures == 0)
		std::printf("OK: the same as the C++ code\n");
	else
		std::fprintf(stderr, "%d differences\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
