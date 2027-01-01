// Compares the update, Windows information, portable layout and web game rules of Rust with the C++ code they
// replaced (written here as models of it). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_self_update.h"
#include "es_rust_web_games.h"
#include "es_rust_windows_information.h"
#include "es_rust_windows_layout.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <sys/wait.h>
#include <utility>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return count == 0 ? 0 : generator() % count;
	}

	bool coin()
	{
		return below(2) == 0;
	}

	void check(bool same, const char* what, const std::string& detail = "")
	{
		if (!same && ++failures <= 20)
			std::printf("FAIL %s %s\n", what, detail.c_str());
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(list.size())];
	}

	const std::vector<std::string> PIECES = {
		"", "a", "Mario", " ", "\t", "\r", "\n", "..", "a..b", "/", "\\", "?", "#", "=",
		"Windows 10", "Windows 10 Pro", "Windows 11", "windows 10", "22000", "21999", "22631",
		"  +22000", "-1", "0", " (build ", "-", ".", "\x01", "\x7f", "\xC3\xA9", "\xC3", "\xFF", "v1.2.3"
	};

	const std::vector<std::string> PATH_PIECES = {
		"", "a", "roms", "ROMs", "/", "\\", ".", "..", " ", "\t", "\n", "x.y", "C:", "//nas", "\xC3\xA9", "\xFF", "challenges-history.json"
	};

	std::string randomFrom(const std::vector<std::string>& pieces, size_t most)
	{
		std::string result;
		for (size_t count = below(most + 1); count > 0; --count)
			result += pieces[below(pieces.size())];
		return result;
	}

	std::string randomText()
	{
		return randomFrom(PIECES, 4);
	}

	std::string randomPath()
	{
		return randomFrom(PATH_PIECES, 4);
	}

	std::string oldToLower(std::string value)
	{
		value.resize(es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	// ================= Updates =================

	bool oldIsSafePart(const std::string& text)
	{
		return !text.empty() && text.find_first_of("\\/?# \t\r\n") == std::string::npos && text.find("..") == std::string::npos;
	}

	std::string oldChannel(const std::string& choice)
	{
		return choice == "beta" ? "beta" : "stable";
	}

	std::string oldPackageUrl(const std::string& releases, const std::string& channel, const std::string& tag, const std::string& file)
	{
		std::string base = releases;
		while (!base.empty() && base.back() == '/')
			base.pop_back();
		const std::string place = channel == "beta" ? "/download/" + tag : "/latest/download";
		return base + place + "/" + file;
	}

	std::string oldWindowsPlatform(bool hasUninstaller)
	{
		return hasUninstaller ? "windows-x86_64" : "not-packaged";
	}

	bool oldWindowsCanInstall(const std::string& platform)
	{
		return platform == "windows-x86_64";
	}

	std::string oldInPathCommand(const std::string& program)
	{
		return "command -v " + program + " >/dev/null 2>&1";
	}

	int oldExitCode(int status)
	{
		return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
	}

	void compareUpdates()
	{
		for (int i = 0; i < 3000; ++i)
		{
			const std::string textValue = randomText();
			check(es_self_update_is_safe_part(view(textValue)) == oldIsSafePart(textValue), "safe part", textValue);

			const std::string choice = pick({ "beta", "stable", "BETA", "", "beta ", "stable\n" }) + (below(3) == 0 ? randomText() : "");
			std::string channel;
			es_self_update_channel(view(choice), &channel, append);
			check(channel == oldChannel(choice), "channel", choice);

			const std::string releases = pick({
				"https://github.com/JyuHo/emulationstation-re/releases",
				"base///", "base//", "///", "", "x/", "https://a/b//c///"
			});
			const std::string tag = randomText();
			const std::string file = randomText();
			std::string url;
			es_self_update_package_url(view(releases), view(channel), view(tag), view(file), &url, append);
			check(url == oldPackageUrl(releases, channel, tag, file), "package url", releases + " " + channel + " " + tag + " " + file);

			const bool hasUninstaller = coin();
			std::string platform;
			es_self_update_windows_platform(hasUninstaller, &platform, append);
			check(platform == oldWindowsPlatform(hasUninstaller), "platform choice", platform);
			check(es_self_update_windows_can_install(view(platform)) == oldWindowsCanInstall(platform), "can install", platform);

			const std::string program = randomText();
			std::string command;
			es_self_update_in_path_command(view(program), &command, append);
			check(command == oldInPathCommand(program), "in path command", program);
		}
		const int statuses[] = { 0, 1, 2, 0x100, 0x7f00, 0x10000, 0xff00, 256 * 126, 256 * 127, 9, 0x7f, -1, -2, 0x40000000 };
		for (int status : statuses)
			check(es_self_update_exit_code(status) == oldExitCode(status), "exit code", std::to_string(status));
		for (int i = 0; i < 5000; ++i)
		{
			const int status = static_cast<int>(generator());
			check(es_self_update_exit_code(status) == oldExitCode(status), "exit code random", std::to_string(status));
		}
	}

	// ================= Windows information =================

	std::string oldVersionText(std::string product, const std::string& version, const std::string& build)
	{
		if (!build.empty() && std::atoi(build.c_str()) >= 22000 && product.rfind("Windows 10", 0) == 0)
			product.replace(0, 10, "Windows 11");
		std::string text = product.empty() ? "Windows" : product;
		if (!version.empty())
			text += " " + version;
		if (!build.empty())
			text += " (build " + build + ")";
		return text;
	}

	std::string oldProcessorText(const std::string& name, bool hasIdentifier, const std::string& identifier, const std::string& architecture, uint32_t logicalProcessors)
	{
		std::string value = name;
		if (value.empty())
		{
			if (hasIdentifier)
				value = identifier;
		}
		if (value.empty())
			value = architecture;
		if (logicalProcessors > 1)
			value += " (" + std::to_string(logicalProcessors) + " logical processors)";
		return value;
	}

	std::string oldMemoryText(uint64_t totalPhysicalBytes)
	{
		const double gigabytes = totalPhysicalBytes / (1024.0 * 1024.0 * 1024.0);
		char text[64];
		if (std::fabs(gigabytes - std::round(gigabytes)) < 0.1)
			std::snprintf(text, sizeof(text), "%.0f GB", gigabytes);
		else
			std::snprintf(text, sizeof(text), "%.1f GB", gigabytes);
		return text;
	}

	std::string oldTrim(const std::string& value)
	{
		static const std::string BLANKS = " \t\r\n";
		const size_t begin = value.find_first_not_of(BLANKS);
		if (begin == std::string::npos)
			return "";
		const size_t end = value.find_last_not_of(BLANKS);
		return value.substr(begin, end - begin + 1);
	}

	std::string oldGraphicsText(const std::vector<std::string>& devices, const std::string& fallback)
	{
		std::vector<std::string> names;
		for (const std::string& device : devices)
		{
			const std::string name = oldTrim(device);
			if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
				names.push_back(name);
		}
		if (names.empty() && !fallback.empty())
			names.push_back(fallback);
		std::string text;
		for (const std::string& name : names)
		{
			if (!text.empty())
				text += ", ";
			text += name;
		}
		return text;
	}

	void compareWindowsInformation()
	{
		for (int i = 0; i < 4000; ++i)
		{
			const std::string product = pick({ "", "Windows", "Windows 10", "Windows 10 Pro", "Windows 10 Home", "Windows 11", "windows 10" }) + (below(4) == 0 ? randomText() : "");
			const std::string version = pick({ "", "22H2", "23H2", "2009" }) + (below(5) == 0 ? randomText() : "");
			const std::string build = pick({ "", "0", "1", "19045", "21999", "22000", "22000.1", "  +22000", "22631", "-22000", "abc", "22000abc" });
			std::string versionText;
			es_windows_version_text(view(product), view(version), view(build), &versionText, append);
			check(versionText == oldVersionText(product, version, build), "version text", product + "|" + version + "|" + build);

			const std::string name = below(3) == 0 ? "" : randomText();
			const bool hasIdentifier = coin();
			const std::string identifier = randomText();
			const std::string architecture = randomText();
			const uint32_t PROCESSORS[] = { 0, 1, 2, 4, 16, 64, 0xFFFFFFFFu };
			const uint32_t processors = PROCESSORS[below(sizeof(PROCESSORS) / sizeof(PROCESSORS[0]))];
			std::string processorText;
			es_windows_processor_text(view(name), view(hasIdentifier ? identifier : std::string()), view(architecture), processors, &processorText, append);
			check(processorText == oldProcessorText(name, hasIdentifier, identifier, architecture, processors), "processor text", name + "|" + identifier);

			const uint64_t g = 1024ULL * 1024 * 1024;
			const uint64_t BYTE_VALUES[] = { 0, 1, g / 10, g / 10 + 1, 2 * g, 4 * g, 8 * g, 16 * g, 17179869184ULL, 18253611008ULL, 34359738368ULL };
			const uint64_t bytes = below(2) == 0 ? BYTE_VALUES[below(sizeof(BYTE_VALUES) / sizeof(BYTE_VALUES[0]))] : (below(3) == 0 ? generator() : g * below(100) + below(g));
			std::string memoryText;
			es_windows_memory_text(bytes, &memoryText, append);
			check(memoryText == oldMemoryText(bytes), "memory text", std::to_string(bytes));

			std::vector<std::string> devices;
			for (size_t count = below(5); count > 0; --count)
				devices.push_back(pick({ "", " ", "\t", "NVIDIA RTX", "  NVIDIA RTX  ", "Intel UHD", "NVIDIA RTX", "\xC3\x89" "cran" }) + (below(4) == 0 ? randomText() : ""));
			const std::string fallback = pick({ "", "Driver", " Driver ", "Intel" }) + (below(4) == 0 ? randomText() : "");
			std::vector<EsText> deviceTexts;
			for (const std::string& device : devices)
				deviceTexts.push_back(view(device));
			std::string graphicsText;
			es_windows_graphics_text({ deviceTexts.data(), deviceTexts.size() }, view(fallback), &graphicsText, append);
			check(graphicsText == oldGraphicsText(devices, fallback), "graphics text", fallback);
		}

		const uint64_t g = 1024ULL * 1024 * 1024;
		const uint64_t MEMORY_EDGES[] = { 0ULL, 1ULL, g, 2 * g, 4 * g, 8 * g, 16 * g, 32 * g, 6 * g + g / 2, 6 * g + g / 10, 6 * g + g / 10 + 1, 17179869184ULL,
			static_cast<uint64_t>(UINT64_MAX) };
		for (uint64_t value : MEMORY_EDGES)
		{
			std::string memoryText;
			es_windows_memory_text(value, &memoryText, append);
			check(memoryText == oldMemoryText(value), "memory edge", std::to_string(value));
		}
	}

	// ================= Windows layout =================

	struct OldMove
	{
		std::string shown;
		std::string source;
		std::string destination;
		bool operator==(const OldMove&) const = default;
	};

	bool oldIsPortableLayout(const std::string& home, const std::string& data, const std::string& media)
	{
		return data == home + "/library" && media == home + "/media";
	}

	std::vector<OldMove> oldFixedMoves(const std::string& root, const std::string& library, const std::string& media, const std::string& cores)
	{
		std::vector<OldMove> moves;
		auto add = [&](const char* shown, const std::string& source, const std::string& destination)
		{ moves.push_back({ shown, source, destination }); };
		add("ROMs", root + "/ROMs", library + "/roms");
		add("bios", root + "/bios", library + "/bios");
		add("saves", root + "/saves", library + "/saves");
		add("screenshots", root + "/screenshots", library + "/screenshots");
		add("gamelists", root + "/gamelists", library + "/gamelists");
		add("collections", root + "/collections", library + "/collections");
		add("recovery", root + "/recovery", library + "/recovery");
		add("challenges", root + "/challenges", library + "/challenges");
		add("challenges-history.json", root + "/challenges-history.json", library + "/challenges-history.json");
		add("themes", root + "/themes", media + "/themes");
		add("decorations", root + "/decorations", media + "/decorations");
		add("shaders", root + "/shaders", media + "/shaders");
		add("videofilters", root + "/videofilters", media + "/videofilters");
		add("music", root + "/music", media + "/music");
		add("sounds", root + "/sounds", media + "/sounds");
		add("notice.pdf", root + "/notice.pdf", media + "/notice.pdf");
		add("cores", root + "/cores", cores);
		return moves;
	}

	std::optional<std::pair<std::string, std::string>> oldEmulatorMove(const std::string& name, const std::string& standalone)
	{
		const std::string lower = oldToLower(name);
		if (lower == "standalone" || lower == "cores")
			return std::nullopt;
		return std::pair<std::string, std::string> { "emulators/" + name, standalone + "/" + name };
	}

	std::optional<std::string> oldMoveLog(const std::string& home, const std::string& shown, const std::string& destination, uint64_t moved, uint64_t kept, uint64_t failed)
	{
		if (moved == 0 && kept == 0 && failed == 0)
			return std::nullopt;
		const std::string homePrefix = home + "/";
		const std::string target = destination.rfind(homePrefix, 0) == 0 ? destination.substr(homePrefix.size()) : destination;
		std::string line = "WindowsLayout: " + shown + " -> " + target + " (" + std::to_string(moved) + " moved";
		if (kept > 0)
			line += ", " + std::to_string(kept) + " kept in " + shown;
		if (failed > 0)
			line += ", " + std::to_string(failed) + " failed";
		line += ")";
		return line;
	}

	struct OldDefaults
	{
		std::map<std::string, std::string> values;
		std::function<std::string(const std::string&)> resolve;
		std::vector<std::string> sets;
		int saved = 0;
	};

	std::vector<std::string> oldForgetChosenDefaults(OldDefaults& settings, const std::string& root)
	{
		const std::pair<const char*, std::string> chosen[] = {
			{ "RomsFolder", root + "/ROMs" },
			{ "BiosFolder", root + "/bios" },
			{ "SavesFolder", root + "/saves" },
			{ "ScreenshotsFolder", root + "/screenshots" },
		};
		std::vector<std::string> logs;
		bool changed = false;
		for (const auto& folder : chosen)
		{
			const auto found = settings.values.find(folder.first);
			const std::string written = found == settings.values.end() ? "" : found->second;
			if (written.empty())
				continue;
			const std::string resolved = settings.resolve(written);
			if (oldToLower(resolved) != oldToLower(folder.second))
				continue;
			settings.values[folder.first] = "";
			settings.sets.push_back(std::string(folder.first) + "=");
			changed = true;
			logs.push_back(std::string("WindowsLayout: ") + folder.first + " follows the usual folder again");
		}
		if (changed)
			++settings.saved;
		return logs;
	}

	struct NewDefaults
	{
		std::map<std::string, std::string> values;
		std::function<std::string(const std::string&)> resolve;
		std::vector<std::string> sets;
		int saved = 0;
	};

	void newGetSetting(void* out, EsText setting, void* textOut, EsAppend appendCb) noexcept
	{
		const auto* settings = static_cast<NewDefaults*>(out);
		const auto found = settings->values.find(text(setting));
		const std::string value = found == settings->values.end() ? "" : found->second;
		appendCb(textOut, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void newResolveSetting(void* out, EsText written, void* textOut, EsAppend appendCb) noexcept
	{
		const auto* settings = static_cast<NewDefaults*>(out);
		const std::string value = settings->resolve(text(written));
		appendCb(textOut, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void newSetSetting(void* out, EsText setting, EsText value) noexcept
	{
		auto* settings = static_cast<NewDefaults*>(out);
		settings->values[text(setting)] = text(value);
	}

	void newSaveSettings(void* out) noexcept
	{
		static_cast<NewDefaults*>(out)->saved++;
	}

	void compareWindowsLayout()
	{
		for (int i = 0; i < 3000; ++i)
		{
			const std::string home = randomPath();
			const std::string library = randomPath();
			const std::string media = randomPath();
			const std::string cores = randomPath();
			const std::string data = coin() ? home + "/library" : randomPath();
			const std::string mediaPath = coin() ? home + "/media" : randomPath();
			check(es_windows_layout_is_portable(view(home), view(data), view(mediaPath)) == oldIsPortableLayout(home, data, mediaPath), "portable layout", home + "|" + data + "|" + mediaPath);

			std::vector<OldMove> actual;
			const EsWindowsLayoutMoveAdd addMove = [](void* out, EsText shown, EsText source, EsText destination) noexcept
			{ static_cast<std::vector<OldMove>*>(out)->push_back({ text(shown), text(source), text(destination) }); };
			es_windows_layout_fixed_moves(view(home), view(library), view(media), view(cores), &actual, addMove);
			check(actual == oldFixedMoves(home, library, media, cores), "fixed moves", home + "|" + library + "|" + media + "|" + cores);

			const std::string name = pick({ "dolphin", "Standalone", "STANDALONE", "cores", "Cores", "standalone", "x", "" }) + (below(5) == 0 ? randomPath() : "");
			const std::string standalone = randomPath();
			std::optional<std::pair<std::string, std::string>> emulator;
			const EsWindowsLayoutEmulatorMoveAdd addEmulator = [](void* out, EsText shown, EsText destination) noexcept
			{
				static_cast<std::optional<std::pair<std::string, std::string>>*>(out)->emplace(text(shown), text(destination));
			};
			es_windows_layout_emulator_move(view(name), view(standalone), &emulator, addEmulator);
			check(emulator == oldEmulatorMove(name, standalone), "emulator move", name + "|" + standalone);

			const std::string shown = randomPath();
			const std::string destination = coin() ? home + "/library/roms" : randomPath();
			const uint64_t moved = below(3) == 0 ? 0 : below(1000000);
			const uint64_t kept = below(3) == 0 ? 0 : below(1000000);
			const uint64_t failed = below(3) == 0 ? 0 : below(1000000);
			std::string logLine;
			const bool hasLog = es_windows_layout_move_log(view(home), view(shown), view(destination), moved, kept, failed, &logLine, append);
			const auto oldLog = oldMoveLog(home, shown, destination, moved, kept, failed);
			check(hasLog == oldLog.has_value() && (!hasLog || logLine == *oldLog), "move log", shown + "|" + destination);
		}

		for (int i = 0; i < 2000; ++i)
		{
			const std::string home = randomPath();
			OldDefaults oldSettings;
			NewDefaults newSettings;
			const std::vector<std::pair<std::string, std::string>> defaults = {
				{ "RomsFolder", home + "/ROMs" },
				{ "BiosFolder", home + "/bios" },
				{ "SavesFolder", home + "/saves" },
				{ "ScreenshotsFolder", home + "/screenshots" },
			};
			for (const auto& [setting, former] : defaults)
			{
				const int kind = static_cast<int>(below(6));
				std::string written;
				if (kind == 0)
					written = "";
				else if (kind == 1)
					written = former;
				else if (kind == 2)
					written = std::string(former.rbegin(), former.rend());
				else if (kind == 3)
					written = "~/other";
				else if (kind == 4)
					written = pick({ "~/ROMs", "~/bios", "~/saves", "~/screenshots", "/absolute/path" });
				else
					written = randomPath();
				oldSettings.values[setting] = written;
				newSettings.values[setting] = written;
			}
			const int resolverKind = static_cast<int>(below(5));
			auto resolver = [&, resolverKind](const std::string& written) -> std::string
			{
				if (resolverKind == 0)
					return written;
				if (resolverKind == 1)
					return std::string(written.rbegin(), written.rend());
				if (resolverKind == 2)
					return written + "/";
				if (resolverKind == 3)
				{
					if (written == "~/ROMs")
						return defaults[0].second;
					if (written == "~/bios")
						return defaults[1].second;
					if (written == "~/saves")
						return defaults[2].second;
					if (written == "~/screenshots")
						return defaults[3].second;
					return written;
				}
				return home + "/" + written;
			};
			oldSettings.resolve = resolver;
			newSettings.resolve = resolver;

			const auto oldLogs = oldForgetChosenDefaults(oldSettings, home);
			std::vector<std::string> newLogs;
			const EsWindowsLayoutLogAdd addLog = [](void* out, EsText line) noexcept
			{ static_cast<std::vector<std::string>*>(out)->push_back(text(line)); };
			const EsWindowsLayoutDefaultsHost host = { &newSettings, newGetSetting, newResolveSetting, newSetSetting, newSaveSettings };
			es_windows_layout_forget_defaults(&host, view(home), &newLogs, addLog);
			check(newLogs == oldLogs && newSettings.values == oldSettings.values && newSettings.saved == oldSettings.saved, "forget defaults", home);
		}
	}

	// ================= Web games =================

	std::string oldGameId(const std::string& path)
	{
		std::string id;
		es_md5_text(view(path), &id, append);
		return id;
	}

	struct TreeNode
	{
		int type = 1;   // 1 game, 2 folder, 3 placeholder
		std::string path;
		std::vector<TreeNode*> children;
	};

	TreeNode* oldFindFileById(TreeNode* root, const std::string& id)
	{
		std::vector<TreeNode*> stack = { root };
		while (!stack.empty())
		{
			TreeNode* current = stack.back();
			stack.pop_back();
			for (TreeNode* child : current->children)
			{
				if (child->type == 2)
					stack.push_back(child);
				else if (oldGameId(child->path) == id)
					return child;
			}
		}
		return nullptr;
	}

	std::vector<TreeNode*> oldSystemGames(TreeNode* root)
	{
		std::vector<TreeNode*> files;
		std::vector<TreeNode*> stack = { root };
		while (!stack.empty())
		{
			TreeNode* current = stack.back();
			stack.pop_back();
			for (TreeNode* child : current->children)
			{
				files.push_back(child);
				if (child->type == 2)
					stack.push_back(child);
			}
		}
		std::vector<TreeNode*> games;
		for (TreeNode* file : files)
			if (file->type == 1)
				games.push_back(file);
		return games;
	}

	void treeChildren(void*, void* folder, void* out, EsWebObjectAdd add) noexcept
	{
		const auto* node = static_cast<TreeNode*>(folder);
		if (node == nullptr)
			return;
		for (TreeNode* child : node->children)
			add(out, child);
	}

	bool treeIsFolder(void*, void* node) noexcept
	{
		const auto* value = static_cast<TreeNode*>(node);
		return value != nullptr && value->type == 2;
	}

	void treePath(void*, void* node, void* out, EsAppend appendCb) noexcept
	{
		const auto* value = static_cast<TreeNode*>(node);
		if (value == nullptr)
			return;
		appendCb(out, reinterpret_cast<const uint8_t*>(value->path.data()), value->path.size());
	}

	TreeNode* makeTree(std::deque<TreeNode>& nodes, int depth)
	{
		nodes.emplace_back();
		TreeNode* node = &nodes.back();
		node->type = depth == 0 ? 2 : static_cast<int>(below(3) == 0 ? 3 : below(2) == 0 ? 2 : 1);
		node->path = depth == 0 ? "/root" : "/root/" + randomPath() + std::to_string(nodes.size());
		if (node->type == 2 && depth < 4)
		{
			for (size_t count = below(4); count > 0; --count)
				node->children.push_back(makeTree(nodes, depth + 1));
		}
		return node;
	}

	struct SearchGame
	{
		std::string path;
		std::string fullPath;
	};

	struct SearchSystem
	{
		bool collection = false;
		bool gameSystem = true;
		std::vector<SearchGame> games;
	};

	struct SearchModel
	{
		std::vector<SearchSystem> systems;
	};

	const SearchGame* oldFindGame(const SearchModel& model, const std::string& path)
	{
		for (const SearchSystem& system : model.systems)
		{
			if (system.collection || !system.gameSystem)
				continue;
			for (const SearchGame& game : system.games)
				if (game.fullPath == path || game.path == path)
					return &game;
		}
		return nullptr;
	}

	void searchSystemsAdd(void* context, void* out, EsWebObjectAdd add) noexcept
	{
		auto* model = static_cast<SearchModel*>(context);
		for (SearchSystem& system : model->systems)
			add(out, &system);
	}

	bool searchIsCollection(void*, void* system) noexcept
	{
		const auto* value = static_cast<SearchSystem*>(system);
		return value != nullptr && value->collection;
	}

	bool searchIsGameSystem(void*, void* system) noexcept
	{
		const auto* value = static_cast<SearchSystem*>(system);
		return value != nullptr && value->gameSystem;
	}

	void searchGames(void*, void* system, void* out, EsWebObjectAdd add) noexcept
	{
		auto* value = static_cast<SearchSystem*>(system);
		if (value == nullptr)
			return;
		for (SearchGame& game : value->games)
			add(out, &game);
	}

	void searchPath(void*, void* game, void* out, EsAppend appendCb) noexcept
	{
		const auto* value = static_cast<SearchGame*>(game);
		if (value == nullptr)
			return;
		appendCb(out, reinterpret_cast<const uint8_t*>(value->path.data()), value->path.size());
	}

	void searchFullPath(void*, void* game, void* out, EsAppend appendCb) noexcept
	{
		const auto* value = static_cast<SearchGame*>(game);
		if (value == nullptr)
			return;
		appendCb(out, reinterpret_cast<const uint8_t*>(value->fullPath.data()), value->fullPath.size());
	}

	struct CollectionSystem
	{
		bool collection = false;
		std::vector<std::string> paths;
	};

	std::vector<CollectionSystem*> oldCollectionsWithPath(std::vector<CollectionSystem>& systems, const std::string& path)
	{
		std::vector<CollectionSystem*> result;
		for (CollectionSystem& system : systems)
			if (system.collection && std::find(system.paths.begin(), system.paths.end(), path) != system.paths.end())
				result.push_back(&system);
		return result;
	}

	size_t collectionCount(void* context) noexcept
	{
		return static_cast<std::vector<CollectionSystem>*>(context)->size();
	}

	void* collectionAt(void* context, size_t place) noexcept
	{
		auto* systems = static_cast<std::vector<CollectionSystem>*>(context);
		return place < systems->size() ? static_cast<void*>(&(*systems)[place]) : nullptr;
	}

	bool collectionIsCollection(void*, void* system) noexcept
	{
		const auto* value = static_cast<CollectionSystem*>(system);
		return value != nullptr && value->collection;
	}

	bool collectionHasPath(void*, void* system, EsText path) noexcept
	{
		const auto* value = static_cast<CollectionSystem*>(system);
		if (value == nullptr)
			return false;
		const std::string wanted = text(path);
		return std::find(value->paths.begin(), value->paths.end(), wanted) != value->paths.end();
	}

	void compareWebGames()
	{
		for (int i = 0; i < 100; ++i)
		{
			const bool collection = coin();
			const bool group = coin();
			const bool game = coin();
			const bool root = coin();
			const bool oldValue = !(collection || group || !game || !root);
			check(es_web_is_folder_system(collection, group, game, root) == oldValue, "folder system");
		}

		for (int i = 0; i < 2000; ++i)
		{
			const std::string path = randomText();
			std::string id;
			es_web_game_id(view(path), &id, append);
			check(id == oldGameId(path), "game id", path);
		}

		for (int i = 0; i < 1500; ++i)
		{
			std::deque<TreeNode> nodes;
			TreeNode* root = makeTree(nodes, 0);
			EsWebGameTreeHost host = { nullptr, treeChildren, treeIsFolder, treePath };
			std::string wanted;
			if (coin() && !nodes.empty())
			{
				const TreeNode& chosen = nodes[below(nodes.size())];
				wanted = oldGameId(chosen.path);
				if (below(8) == 0)
					wanted = oldToLower(wanted);
			}
			else
				wanted = oldGameId(randomPath());
			TreeNode* found = static_cast<TreeNode*>(es_web_find_file_by_id(&host, root, view(wanted)));
			check(found == oldFindFileById(root, wanted), "find file id", wanted);

			std::vector<TreeNode*> files;
			const EsWebObjectAdd addFile = [](void* out, void* file) noexcept
			{ static_cast<std::vector<TreeNode*>*>(out)->push_back(static_cast<TreeNode*>(file)); };
			es_web_list_files(&host, root, &files, addFile);
			std::vector<TreeNode*> expectedFiles;
			for (TreeNode* file : files)
				if (file->type == 1)
					expectedFiles.push_back(file);
			check(expectedFiles == oldSystemGames(root), "system games order");
			std::vector<TreeNode*> oldNonFolders;
			{
				std::vector<TreeNode*> all;
				std::vector<TreeNode*> stack = { root };
				while (!stack.empty())
				{
					TreeNode* current = stack.back();
					stack.pop_back();
					for (TreeNode* child : current->children)
					{
						if (child->type == 2)
							stack.push_back(child);
						else
							all.push_back(child);
					}
				}
				oldNonFolders = all;
			}
			check(files == oldNonFolders, "list files order");
		}

		for (int i = 0; i < 2000; ++i)
		{
			SearchModel model;
			for (size_t systemCount = below(5); systemCount > 0; --systemCount)
			{
				SearchSystem system;
				system.collection = below(4) == 0;
				system.gameSystem = below(3) != 0;
				for (size_t gameCount = below(4); gameCount > 0; --gameCount)
				{
					SearchGame game;
					game.path = randomPath();
					game.fullPath = coin() ? game.path : randomPath();
					system.games.push_back(game);
				}
				model.systems.push_back(system);
			}
			std::string wanted = randomPath();
			if (coin() && !model.systems.empty())
			{
				const auto& system = model.systems[below(model.systems.size())];
				if (!system.games.empty())
				{
					const auto& game = system.games[below(system.games.size())];
					wanted = coin() ? game.path : game.fullPath;
				}
			}
			const auto expected = oldFindGame(model, wanted);
			const EsWebGameSearchHost host = { &model, searchSystemsAdd, searchIsCollection, searchIsGameSystem, searchGames, searchPath, searchFullPath };
			const auto found = static_cast<const SearchGame*>(es_web_find_game_by_path(&host, view(wanted)));
			check(found == expected, "find game path", wanted);
		}

		for (int i = 0; i < 2000; ++i)
		{
			std::vector<CollectionSystem> systems;
			for (size_t count = below(6); count > 0; --count)
			{
				CollectionSystem system;
				system.collection = coin();
				for (size_t pathCount = below(3); pathCount > 0; --pathCount)
					system.paths.push_back(randomPath());
				systems.push_back(system);
			}
			const std::string wanted = coin() ? randomPath() : (systems.empty() || systems[0].paths.empty() ? "" : systems[0].paths[0]);
			const auto expected = oldCollectionsWithPath(systems, wanted);
			std::vector<CollectionSystem*> actual;
			const EsWebObjectAdd addCollection = [](void* out, void* system) noexcept
			{ static_cast<std::vector<CollectionSystem*>*>(out)->push_back(static_cast<CollectionSystem*>(system)); };
			const EsWebCollectionsHost host = { &systems, collectionCount, collectionAt, collectionIsCollection, collectionHasPath };
			es_web_collections_with_path(&host, view(wanted), &actual, addCollection);
			check(actual == expected, "collections path", wanted);
		}

		for (int i = 0; i < 1000; ++i)
		{
			const std::string game = below(3) == 0 ? "" : randomText();
			const std::pair<uint16_t, std::string> oldRunning = game.empty() ? std::pair<uint16_t, std::string> { 201, "{\"msg\":\"NO GAME RUNNING\"}" }
			                                                                : std::pair<uint16_t, std::string> { 200, game };
			std::string body;
			uint16_t status = 200;
			es_web_running_game_reply(view(game), &body, append, &status);
			check(status == oldRunning.first && body == oldRunning.second, "running reply", game);

			const bool idle = coin();
			const uint16_t oldIdleStatus = idle ? 200 : 201;
			const char* oldIdleBody = idle ? "[ true ]" : "[ false ]";
			body.clear();
			status = 200;
			es_web_idle_reply(idle, &body, append, &status);
			check(status == oldIdleStatus && body == oldIdleBody, "idle reply");
		}
	}
}   // namespace

int main()
{
	compareUpdates();
	compareWindowsInformation();
	compareWindowsLayout();
	compareWebGames();

	std::printf("app updates and network parity: %zu failure(s)\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
