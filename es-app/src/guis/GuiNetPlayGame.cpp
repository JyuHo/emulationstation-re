// Game resolution and launch of the netplay screen: the lobby core name is mapped to the libretro
// name, the local file is searched in parallel over the netplay systems, and the chosen game opens
// the join/spectate dialog with the address of the host.
#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "guis/GuiSettings.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <future>
#include <map>
#include <string>
#include <vector>

// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
static std::map<std::string, std::string> coreList = {
	{ "Beetle NeoPop", "mednafen_ngp" },
	{ "Beetle PCE Fast", "pce" },
	{ "Beetle SuperGrafx", "mednafen_supergrafx" },
	{ "Beetle VB", "vb" },
	{ "Beetle WonderSwan", "mednafen_wswan" },
	{ "DOSBox-SVN", "dosbox" },
	{ "EightyOne", "81" },
	{ "FB Alpha 2012 Neo Geo", "fbalpha2012_neogeo" },
	{ "FB Alpha 2012", "fbalpha2012" },
	{ "FB Alpha", "fbalpha" },
	{ "FinalBurn Neo", "fbneo" },
	{ "Game & Watch", "gw" },
	{ "Genesis Plus GX", "genesisplusgx" },
	{ "MAME 2000", "imame4all" },
	{ "MAME 2003 (0.78)", "mame2003" },
	{ "MAME 2003-Plus", "mame078plus" },
	{ "MAME 2010", "mame0139" },
	{ "MAME 2014", "mame2014" },
	{ "PCSX-ReARMed", "pcsx_rearmed" },
	{ "Snes9x 2002", "pocketsnes" },
	{ "Snes9x 2010", "snes9x_next" },
	{
	    "TGB Dual",
	    "tgbdual",
	},
	{ "VICE x64", "vice" }
};

// The systems are searched in parallel; the first match of the futures wins. A core is matched
// against the libretro names of the system, and the names are normalized (case, underscores,
// punctuation and parentheses) so that a lobby name still finds the local file.
FileData* GuiNetPlay::getFileData(const std::string& gameInfo, bool crc, const std::string& coreName)
{
	auto normalizeName = [](const std::string& name)
	{
		auto ret = Utils::String::toLower(name);
		ret = Utils::String::replace(ret, "_", " ");
		ret = Utils::String::replace(ret, ".", "");
		ret = Utils::String::replace(ret, "'", "");
		return Utils::String::removeParenthesis(ret);
	};

	std::string lowCore;

	auto coreInfo = coreList.find(coreName);
	if (coreInfo != coreList.cend())
		lowCore = Utils::String::toLower(coreInfo->second);
	else
		lowCore = Utils::String::toLower(Utils::String::replace(coreName, " ", "_"));

	std::string normalizedName = normalizeName(gameInfo);
	std::string normalizedNameNoSpace = Utils::String::replace(normalizedName, " ", "");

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

		futures.push_back(std::async(std::launch::async, [sys, crc, gameInfo, normalizedName, normalizedNameNoSpace, &normalizeName]() -> FileData*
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
					std::string stem = normalizeName(file->getName());
					if (stem == normalizedName)
						return file;

					stem = normalizeName(Utils::FileSystem::getStem(file->getPath()));
					if (stem == normalizedName)
						return file;

					stem = Utils::String::replace(normalizeName(file->getName()), " ", "");
					if (stem == Utils::String::replace(normalizedName, " ", ""))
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

	auto coreInfo = coreList.find(entry.core_name);
	if (coreInfo != coreList.cend())
		options.core = coreInfo->second;
	else
		options.core = Utils::String::toLower(Utils::String::replace(entry.core_name, " ", "_"));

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

	std::string coreName;

	auto coreInfo = coreList.find(core_name);
	if (coreInfo != coreList.cend())
		coreName = coreInfo->second;
	else
		coreName = Utils::String::toLower(Utils::String::replace(core_name, " ", "_"));

	for (auto& emul : file->getSourceFileData()->getSystem()->getEmulators())
		for (auto& core : emul.cores)
			if (core.name == coreName)
				return true;

	return false;
}
