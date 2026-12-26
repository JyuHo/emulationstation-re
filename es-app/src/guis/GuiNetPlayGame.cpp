// Game resolution and launch of the netplay screen: the lobby core name is mapped to the libretro
// name, the local file is searched in parallel over the netplay systems, and the chosen game opens
// the join/spectate dialog with the address of the host.
#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "es_rust.h"
#include "guis/GuiSettings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <future>
#include <string>
#include <vector>

// The names of the cores and of the games are compared in Rust: rust/es-utils/src/netplay_games.rs
static std::string coreOf(const std::string& lobbyName)
{
	std::string core;
	es_netplay_core(Utils::RustText::view(lobbyName), &core, Utils::RustText::append);
	return core;
}

// The systems are searched in parallel; the first match of the futures wins. A core is matched
// against the libretro names of the system, and the names are normalized (case, underscores,
// punctuation and parentheses) so that a lobby name still finds the local file.
FileData* GuiNetPlay::getFileData(const std::string& gameInfo, bool crc, const std::string& coreName)
{
	const std::string lowCore = coreOf(coreName);
	std::string wantedName;
	es_netplay_game_name(Utils::RustText::view(gameInfo), &wantedName, Utils::RustText::append);

	std::vector<std::future<FileData*>> futures;
	for (auto sys : SystemData::sSystemVector)
	{
		if (!sys->isNetplaySupported())
			continue;

		if (!crc)
		{
			bool coreExists = false;

			for (auto& emul : sys->getEmulators())
				for (auto& core : emul.cores)
					if (Utils::String::toLower(core.name) == lowCore)
					{
						coreExists = true;
						break;
					}

			if (!coreExists)
				continue;
		}

		futures.push_back(std::async(std::launch::async, [sys, crc, gameInfo, wantedName]() -> FileData*
		    {
			for (auto file : sys->getRootFolder()->getFilesRecursive(GAME, false, sys))
			{
				if (file->isRemote())   // RomM game not downloaded yet
					continue;

				if (crc)
				{
					if (file->getMetadata(MetaDataId::Crc32) == gameInfo)
						return file;

					continue;
				}
				else
				{
					const std::string name = file->getName();
					const std::string stem = Utils::FileSystem::getStem(file->getPath());
					if (es_netplay_is_game(Utils::RustText::view(name), Utils::RustText::view(stem), Utils::RustText::view(wantedName)))
						return file;
				}
			}
			return nullptr; }));
	}

	for (auto& fut : futures)
	{
		FileData* file = fut.get();
		if (file != nullptr)
			return file;
	}

	return nullptr;
}

void GuiNetPlay::launchGame(LobbyAppEntry entry)   // NOLINT(performance-unnecessary-value-param)
{
	LaunchGameOptions options;
	options.netPlayMode = CLIENT;

	if (entry.host_method == 3)
	{
		options.ip = entry.mitm_ip;
		options.port = entry.mitm_port;
		options.session = entry.mitm_session;
	}
	else
	{
		options.ip = entry.ip;
		options.port = entry.port;
	}

	options.core = coreOf(entry.core_name);

	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;

	GuiSettings* msgBox = new GuiSettings(mWindow, _("CONNECT TO NETPLAY"));
	msgBox->setSubTitle(entry.game_name);
	msgBox->setTag("popup");

	std::shared_ptr<TextComponent> ed = nullptr;

	msgBox->addEntry(_U("\uF144 ") + _("JOIN GAME"), false, [this, msgBox, entry, options, ed]
	    {		
		const LaunchGameOptions& opts = options;
		ViewController::get()->launch(entry.fileData, opts);

		auto pthis = this;
		msgBox->close();
		delete pthis; });

	msgBox->addEntry(_U("\uF06E ") + _("WATCH GAME"), false, [this, msgBox, entry, options, ed]
	    {
		LaunchGameOptions opts = options;
		opts.netPlayMode = NetPlayMode::SPECTATOR;
		ViewController::get()->launch(entry.fileData, opts);

		auto pthis = this;
		msgBox->close();
		delete pthis; });

	mWindow->pushGui(msgBox);
}

bool GuiNetPlay::coreExists(FileData* file, std::string core_name)   // NOLINT(performance-unnecessary-value-param)
{
	if (file == nullptr)
		return false;

	if (core_name.empty())
		return false;

	const std::string coreName = coreOf(core_name);
	for (auto& emul : file->getSourceFileData()->getSystem()->getEmulators())
		for (auto& core : emul.cores)
			if (core.name == coreName)
				return true;

	return false;
}
