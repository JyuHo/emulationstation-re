// The first start after the update to the grouped portable layout of Windows: every folder of the former flat layout
// is moved to its new place, without overwriting anything already there.
#include "windows/WindowsLayout.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_windows_layout.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

namespace
{
	std::vector<std::string> pendingLogs;

	bool isPortableLayout()
	{
		const std::string home = Paths::getHomePath();
		return Paths::getDataPath() == home + "/library" && Paths::getMediaPath() == home + "/media";
	}

	void move(const std::string& shown, const std::string& source, const std::string& destination)
	{
		if (!Utils::FileSystem::exists(source))
			return;

		const EsMoveCounts counts = es_windows_layout_merge(Utils::RustText::view(source), Utils::RustText::view(destination));
		if (counts.moved == 0 && counts.kept == 0 && counts.failed == 0)
			return;

		const std::string home = Paths::getHomePath() + "/";
		const std::string target = Utils::String::startsWith(destination, home) ? destination.substr(home.size()) : destination;
		std::string line = "WindowsLayout: " + shown + " -> " + target + " (" + std::to_string(counts.moved) + " moved";
		if (counts.kept > 0)
			line += ", " + std::to_string(counts.kept) + " kept in " + shown;
		if (counts.failed > 0)
			line += ", " + std::to_string(counts.failed) + " failed";
		line += ")";
		pendingLogs.push_back(line);
	}

	void moveFolders()
	{
		const std::string root = Paths::getHomePath();
		const std::string library = Paths::getDataPath();
		const std::string media = Paths::getMediaPath();
		const std::string standalone = Paths::getEmulatorsPath();
		const std::string cores = Paths::getCoresPath();

		move("ROMs", root + "/ROMs", library + "/roms");
		move("bios", root + "/bios", library + "/bios");
		move("saves", root + "/saves", library + "/saves");
		move("screenshots", root + "/screenshots", library + "/screenshots");
		move("gamelists", root + "/gamelists", library + "/gamelists");
		move("collections", root + "/collections", library + "/collections");
		move("recovery", root + "/recovery", library + "/recovery");
		move("challenges", root + "/challenges", library + "/challenges");
		move("challenges-history.json", root + "/challenges-history.json", library + "/challenges-history.json");

		move("themes", root + "/themes", media + "/themes");
		move("decorations", root + "/decorations", media + "/decorations");
		move("shaders", root + "/shaders", media + "/shaders");
		move("videofilters", root + "/videofilters", media + "/videofilters");
		move("music", root + "/music", media + "/music");
		move("sounds", root + "/sounds", media + "/sounds");
		move("notice.pdf", root + "/notice.pdf", media + "/notice.pdf");

		move("cores", root + "/cores", cores);

		// The old emulators folder is now the root of the new one: move what it held into emulators/standalone
		const std::string oldEmulators = root + "/emulators";
		if (Utils::FileSystem::isDirectory(oldEmulators))
		{
			for (const std::string& entry : Utils::FileSystem::getDirContent(oldEmulators, false, true))
			{
				const std::string name = Utils::FileSystem::getFileName(entry);
				const std::string lower = Utils::String::toLower(name);
				if (lower == "standalone" || lower == "cores")
					continue;
				move("emulators/" + name, entry, standalone + "/" + name);
			}
			Utils::FileSystem::removeDirectory(oldEmulators);   // only when every entry left it
		}
	}

	void forgetChosenDefaults()
	{
		if (!Utils::FileSystem::exists(Paths::getConfigPath() + "/es_settings.cfg"))
			return;

		const std::string root = Paths::getHomePath();
		const struct
		{
			const char* setting;
			std::string formerDefault;
		} chosen[] = {
			{ "RomsFolder", root + "/ROMs" },
			{ "BiosFolder", root + "/bios" },
			{ "SavesFolder", root + "/saves" },
			{ "ScreenshotsFolder", root + "/screenshots" },
		};

		bool changed = false;
		for (const auto& folder : chosen)
		{
			const std::string written = Settings::getInstance()->getString(folder.setting);
			if (written.empty())
				continue;
			const std::string resolved = Utils::FileSystem::getGenericPath(Utils::FileSystem::resolveRelativePath(written, "", true));
			if (Utils::String::toLower(resolved) != Utils::String::toLower(folder.formerDefault))
				continue;
			Settings::getInstance()->setString(folder.setting, "");
			changed = true;
			pendingLogs.push_back(std::string("WindowsLayout: ") + folder.setting + " follows the usual folder again");
		}
		if (changed)
			Settings::getInstance()->saveFile();
	}
}   // namespace

void WindowsLayout::migrate()
{
	pendingLogs.clear();
	if (!isPortableLayout())
		return;
	moveFolders();
	forgetChosenDefaults();
}

void WindowsLayout::logMigration()
{
	for (const std::string& line : pendingLogs)
		LOG(LogInfo) << line;
	pendingLogs.clear();
}
