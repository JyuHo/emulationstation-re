// The first start after the update to the grouped portable layout of Windows: every folder of the former flat layout
// is moved to its new place, without overwriting anything already there.
#include "windows/WindowsLayout.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_windows_layout.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "windows/WindowsLayoutHost.h"

#include <string>
#include <vector>

namespace
{
	std::vector<std::string> pendingLogs;

	bool isPortableLayout()
	{
		return windowsLayoutIsPortable(Paths::getHomePath(), Paths::getDataPath(), Paths::getMediaPath());
	}

	void move(const std::string& shown, const std::string& source, const std::string& destination)
	{
		if (!Utils::FileSystem::exists(source))
			return;

		const EsMoveCounts counts = es_windows_layout_merge(Utils::RustText::view(source), Utils::RustText::view(destination));
		if (const auto line = windowsLayoutMoveLog(Paths::getHomePath(), shown, destination, counts))
			pendingLogs.push_back(*line);
	}

	void moveFolders()
	{
		const std::string root = Paths::getHomePath();
		const std::string library = Paths::getDataPath();
		const std::string media = Paths::getMediaPath();
		const std::string standalone = Paths::getEmulatorsPath();
		const std::string cores = Paths::getCoresPath();

		for (const WindowsLayoutFixedMove& item : windowsLayoutFixedMoves(root, library, media, cores))
			move(item.shown, item.source, item.destination);

		// The old emulators folder is now the root of the new one: move what it held into emulators/standalone
		const std::string oldEmulators = root + "/emulators";
		if (Utils::FileSystem::isDirectory(oldEmulators))
		{
			for (const std::string& entry : Utils::FileSystem::getDirContent(oldEmulators, false, true))
			{
				const std::string name = Utils::FileSystem::getFileName(entry);
				if (const auto emulator = windowsLayoutEmulatorMove(name, standalone))
					move(emulator->shown, entry, emulator->destination);
			}
			Utils::FileSystem::removeDirectory(oldEmulators);   // only when every entry left it
		}
	}

	void forgetChosenDefaults()
	{
		if (!Utils::FileSystem::exists(Paths::getConfigPath() + "/es_settings.cfg"))
			return;

		for (const std::string& line : windowsLayoutForgetDefaults(Paths::getHomePath()))
			pendingLogs.push_back(line);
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
