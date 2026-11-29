#include "romm/RommSync.h"

#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommPlatforms.h"
#include "romm/RommWork.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/prettywriter.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Romm
{
Window* RommSync::sWindow = nullptr;
std::thread RommSync::sThread;
std::mutex RommSync::sMutex;
std::string RommSync::sStatus;
std::atomic<bool> RommSync::sRunning(false);
std::atomic<bool> RommSync::sCancel(false);
std::atomic<bool> RommSync::sPendingChanges(false);

static const int PAGE_SIZE = 500;

// Increment when the snapshot gains or changes a field, or when the rules deciding which games are
// kept change: a different format makes the next synchronization a full one (an incremental one
// only fetches the games RomM reports changed, so existing games would keep the old data).
static const int SNAPSHOT_FORMAT = 18;
static const int WATERMARK_OVERLAP_SECONDS = 120;

// RomM file categories that come with a game but are not a version of it (as in Grout)
static const std::set<std::string> NOT_PLAYABLE = { "manual", "walkthrough", "soundtrack", "screenshot", "cheat", "patch", "update", "dlc" };

// ---------------------------------------------------------------------------
// Dates (thread-safe, no gmtime/timegm)
// ---------------------------------------------------------------------------

static long long daysFromCivil(long long y, unsigned m, unsigned d)
{
	y -= m <= 2;
	const long long era = (y >= 0 ? y : y - 399) / 400;
	const unsigned yoe = (unsigned)(y - era * 400);
	const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (long long)doe - 719468;
}

static void civilFromDays(long long z, long long& y, unsigned& m, unsigned& d)
{
	z += 719468;
	const long long era = (z >= 0 ? z : z - 146096) / 146097;
	const unsigned doe = (unsigned)(z - era * 146097);
	const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	y = (long long)yoe + era * 400;
	const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	const unsigned mp = (5 * doy + 2) / 153;
	d = doy - (153 * mp + 2) / 5 + 1;
	m = mp < 10 ? mp + 3 : mp - 9;
	y += (m <= 2);
}

// "2026-10-16T10:11:12[.ffffff][Z|+00:00]" -> seconds since epoch (UTC). -1 if not parsable.
long long parseIsoUtc(const std::string& iso)
{
	int Y, M, D, h, mi, s;
	if (iso.size() < 19 || sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &Y, &M, &D, &h, &mi, &s) != 6)
		return -1;

	long long t = daysFromCivil(Y, (unsigned)M, (unsigned)D) * 86400LL + h * 3600LL + mi * 60LL + s;

	// Apply an explicit offset if any (RomM sends UTC, this is only defensive)
	auto tz = iso.find_first_of("+-", 19);
	if (tz != std::string::npos && iso.size() >= tz + 6)
	{
		int oh = 0, om = 0;
		if (sscanf(iso.c_str() + tz + 1, "%2d:%2d", &oh, &om) == 2)
		{
			long long offset = oh * 3600LL + om * 60LL;
			t += (iso[tz] == '+') ? -offset : offset;
		}
	}

	return t;
}

// RomM first_release_date (milliseconds) -> ES date "YYYYMMDDTHHMMSS"
static std::string formatEsDate(long long milliseconds)
{
	if (milliseconds <= 0)
		return "";

	long long days = (milliseconds / 1000) / 86400;
	long long y;
	unsigned m, d;
	civilFromDays(days, y, m, d);

	char buf[48];
	snprintf(buf, sizeof(buf), "%04lld%02u%02uT000000", y, m, d);
	return buf;
}

static std::string localTimeString()
{
	time_t now = time(nullptr);
	struct tm tmv;
#ifdef WIN32
	localtime_s(&tmv, &now);
#else
	localtime_r(&now, &tmv);
#endif
	char buf[32];
	strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
	return buf;
}

// ---------------------------------------------------------------------------

// Percent-encodes what is not valid in a URL path or query (RomM sends "?ts=2026-10-14 23:49:27",
// with a raw space, that curl rejects). Existing %XX sequences and URL delimiters are kept.
static std::string encodeUrlChars(const std::string& url)
{
	static const char* const hex = "0123456789ABCDEF";
	static const std::string allowed = "-._~!$&'()*+,;=:@/?%";

	std::string ret;
	ret.reserve(url.size() + 16);

	for (unsigned char c : url)
	{
		if (isalnum(c) || allowed.find((char)c) != std::string::npos)
			ret += (char)c;
		else
		{
			ret += '%';
			ret += hex[c >> 4];
			ret += hex[c & 15];
		}
	}

	return ret;
}

std::string coverPath(const std::string& coverUrl)
{
	if (coverUrl.empty() || Utils::String::startsWith(coverUrl, "http://") || Utils::String::startsWith(coverUrl, "https://"))
		return "";   // external URLs are never fetched (the RomM token must stay on the RomM server)

	static const std::string prefix = "/assets/romm/resources";

	std::string path = coverUrl;
	if (path.find(prefix) == std::string::npos)
	{
		while (!path.empty() && path[0] == '/')
			path = path.substr(1);

		path = prefix + "/" + path;
	}
	else if (path[0] != '/')
		path = "/" + path;

	return encodeUrlChars(path);
}

// Extension of a server path (before any query string), or defaultExt when it has none that looks valid
static std::string mediaExtension(const std::string& url, const std::string& defaultExt)
{
	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(url.substr(0, url.find('?'))));
	if (ext.size() < 2 || ext.size() > 5)
		return defaultExt;

	for (size_t i = 1; i < ext.size(); i++)
		if (!isalnum((unsigned char)ext[i]))
			return defaultExt;

	return ext;
}

static bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b)
{
	for (size_t i = 0; i < (size_t)Media::Count; i++)
		if (a.mediaUrl[i] != b.mediaUrl[i] || a.mediaFile[i] != b.mediaFile[i])
			return true;

	return false;
}

struct SyncState
{
	std::string server;
	std::string mapping;
	long long watermark = -1;
	int games = 0;
	int format = 1;
	std::string lastSync;
};

static bool writeState(const std::string& path, const SyncState& state)
{
	rapidjson::StringBuffer buffer;
	rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);

	writer.StartObject();
	writer.Key("version");
	writer.Int(1);
	writer.Key("server");
	writer.String(state.server.c_str());
	writer.Key("mapping");
	writer.String(state.mapping.c_str());
	writer.Key("watermark");
	writer.Int64(state.watermark);
	writer.Key("games");
	writer.Int(state.games);
	writer.Key("last_sync");
	writer.String(state.lastSync.c_str());
	writer.Key("format");
	writer.Int(state.format);
	writer.EndObject();

	return writeFileAtomic(path, buffer.GetString());
}

// One RomM rom as a snapshot record. False: not shown (unmapped platform, unsupported multi-file game...).
// ---------------------------------------------------------------------------------------------
// Multi-file games
// ---------------------------------------------------------------------------------------------

// Same rules as RomM's playlist (utils/m3u.py): sheets that describe a disc by pointing at raw
// tracks; those tracks are not discs on their own
static const std::set<std::string> DESCRIPTOR_EXTENSIONS = { ".cue", ".gdi", ".ccd", ".mds" };
static const std::set<std::string> COMPANION_EXTENSIONS = { ".bin", ".raw", ".img", ".sub", ".mdf", ".wav", ".ogg", ".flac", ".mp3" };

// Systems whose games are folders named <game>.<ext> (Batocera es_systems descriptions).
// Used only when ES accepts that extension for the system.
static const std::map<std::string, std::vector<std::string>> FOLDER_EXTENSIONS = {
	{ "dos", { ".pc", ".dos" } },
	{ "atarist", { ".gemdos" } },
	{ "ps3", { ".ps3" } },
	{ "daphne", { ".daphne" } },
	{ "easyrpg", { ".easyrpg" } },
	{ "thextech", { ".smbx" } },
	{ "sonicretro", { ".son" } },
};

static std::string lowerExtension(const std::string& name)
{
	return Utils::String::toLower(Utils::FileSystem::getExtension(name));
}

// "(Disc 2)", "(CD 2)", "(Disk 1 of 2)", "(Disc 2A)", "(Disc B)" -> 2, 2, 1, 2, 2; -1 when none
static int discNumber(const std::string& fileName)
{
	static const std::regex tag("\\((?:disc|disk|cd|disque)(?:\\s*([0-9]+)[a-z]?|\\s+([a-z]))(?:\\s+of\\s+[0-9]+)?\\)", std::regex::icase);

	std::smatch m;
	if (!std::regex_search(fileName, m, tag))
		return -1;

	if (m[1].matched)
		return atoi(m[1].str().c_str());

	return tolower(m[2].str()[0]) - 'a' + 1;
}

// The playlist of a multi-disc game: discs only, numbered discs first and in order, then by name
static std::vector<std::string> playlist(const std::vector<CatalogRecord::Part>& parts)
{
	std::vector<const CatalogRecord::Part*> discs;
	bool hasDescriptor = false;

	for (auto& p : parts)
	{
		std::string ext = lowerExtension(p.path);
		if (ext == ".m3u")
			continue;

		hasDescriptor = hasDescriptor || DESCRIPTOR_EXTENSIONS.count(ext) > 0;
		discs.push_back(&p);
	}

	if (hasDescriptor)
		discs.erase(std::remove_if(discs.begin(), discs.end(), [](const CatalogRecord::Part* p)
		                { return COMPANION_EXTENSIONS.count(lowerExtension(p->path)) > 0; }),
		    discs.end());

	std::stable_sort(discs.begin(), discs.end(), [](const CatalogRecord::Part* a, const CatalogRecord::Part* b)
	    {
			std::string an = Utils::FileSystem::getFileName(a->path), bn = Utils::FileSystem::getFileName(b->path);
			int da = discNumber(an), db = discNumber(bn);

			if ((da < 0) != (db < 0))
				return da >= 0; // numbered discs first

			if (da != db)
				return da < db;

			return an < bn; });

	std::vector<std::string> ret;
	for (auto p : discs)
		ret.push_back(p->path);

	return ret;
}

// A path from the server, relative to the game folder: never outside it
static bool safeRelativePath(const std::string& path)
{
	if (path.empty() || path[0] == '/' || path.find('\\') != std::string::npos || path.find(':') != std::string::npos)
		return false;

	for (auto& segment : Utils::String::split(path, '/', true))
		if (segment == ".." || segment == ".")
			return false;

	return true;
}

// A multi-file game as one ES entry: a playlist (A) or a folder game (B). False: not supported (skipped).
#ifdef BATOCERA
// A package that is not a base game, by its name
static bool isAddonPackage(const std::string& name)
{
	std::string n = Utils::String::toLower(name);
	for (auto tag : { "(dlc)", "(update", "(patch", "(unlock key)", "add-on", "addon" })
		if (n.find(tag) != std::string::npos)
			return true;

	return false;
}

// PS3 games with .pkg installers and licenses (.rap, .edat), whatever their RomM category:
//  - a disc image the system launches (.iso) at the top: the game (kind "ps3addons"); the packages
//    (updates, DLC) and licenses are installed into RPCS3 after its download;
//  - else a PSN game (kind "psn"): base game, a .pkg at the top. ES shows <name>.psn, which
//    batocera-romm-ps3-install writes once it has installed the packages into RPCS3.
static bool buildPsn(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r, const rapidjson::Value*& baseFile)
{
	std::string romFolder = Json::str(rom, "full_path");
	std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
	const rapidjson::Value* base = nullptr;
	const rapidjson::Value* firstTopPkg = nullptr;
	const rapidjson::Value* disc = nullptr;
	std::vector<CatalogRecord::Part> parts;
	long long size = 0;

	for (auto& file : files.GetArray())
	{
		std::string name = Json::str(file, "file_name");
		std::string ext = lowerExtension(name);
		std::string full = Json::str(file, "full_path");
		bool top = romFolder.empty() || !Utils::String::startsWith(full, romFolder + "/") || full.find('/', romFolder.size() + 1) == std::string::npos;

		if (ext != ".pkg" && ext != ".rap" && ext != ".edat")
		{
			if (top && disc == nullptr && ext != ".psn" && extensions.count(ext) > 0)
				disc = &file;

			continue;
		}

		CatalogRecord::Part p;
		p.id = (int)Json::integer(file, "id", 0);
		p.path = !romFolder.empty() && Utils::String::startsWith(full, romFolder + "/") ? full.substr(romFolder.size() + 1) : name;
		p.size = Json::integer(file, "file_size_bytes", 0);

		if (p.id <= 0 || !safeRelativePath(p.path))
			return false;

		if (ext == ".pkg" && p.path.find('/') == std::string::npos)
		{
			if (firstTopPkg == nullptr)
				firstTopPkg = &file;

			if (base == nullptr && !isAddonPackage(name))
				base = &file;
		}

		parts.push_back(p);
		size += p.size;
	}

	if (parts.empty())
		return false;

	if (disc != nullptr)
	{
		r.kind = "ps3addons";
		r.parts = parts;
		r.fileName = Utils::FileSystem::getFileName(Json::str(*disc, "file_name"));
		r.size = Json::integer(*disc, "file_size_bytes", 0) + size;
		baseFile = disc;
		return true;
	}

	if (base == nullptr)
		base = firstTopPkg;   // only packages named as add-ons at the top: the first one

	if (base == nullptr)
		return false;

	std::string name = Utils::FileSystem::getFileName(Json::str(rom, "fs_name"));
	if (lowerExtension(name) == ".pkg")
		name = name.substr(0, name.size() - 4);

	if (name.empty())
		return false;

	r.kind = "psn";
	r.parts = parts;
	r.fileName = name + ".psn";
	r.size = size;
	baseFile = base;
	return true;
}
#endif

#ifdef BATOCERA
// Switch: the game's updates and DLC (.nsp, .nsz), downloaded with it into switch_update/update/
// and switch_update/dlc/. By RomM category, else by title id (...800: update, ...000: a base game).
static void addSwitchAddons(const rapidjson::Value& files, CatalogRecord& r)
{
	static const std::regex titleId("\\[(0100[0-9A-Fa-f]{12})\\]");

	for (auto& file : files.GetArray())
	{
		int id = (int)Json::integer(file, "id", 0);
		std::string name = Utils::FileSystem::getFileName(Json::str(file, "file_name"));
		std::string ext = lowerExtension(name);
		if (id <= 0 || id == r.fileId || (ext != ".nsp" && ext != ".nsz") || !safeRelativePath(name))
			continue;

		std::string folder = Utils::String::toLower(Json::str(file, "category"));
		if (folder != "update" && folder != "dlc")
		{
			std::smatch m;
			if (!std::regex_search(name, m, titleId))
				continue;

			std::string tid = Utils::String::toLower(m[1].str());
			if (Utils::String::endsWith(tid, "000"))
				continue;

			folder = Utils::String::endsWith(tid, "800") ? "update" : "dlc";
		}

		CatalogRecord::Part p;
		p.id = id;
		p.path = folder + "/" + name;
		p.size = Json::integer(file, "file_size_bytes", 0);
		r.parts.push_back(p);
		r.size += p.size;
	}

	if (!r.parts.empty())
		r.kind = "switchaddons";
}
#endif

static bool buildMultiFile(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r, const rapidjson::Value*& firstFile)
{
	std::set<std::string> extensions = RommCatalog::getSystemExtensions(r.system);
	if (extensions.empty())
		return false;

	std::string name = Utils::FileSystem::getFileName(Json::str(rom, "fs_name"));
	std::string romFolder = Json::str(rom, "full_path");
	if (name.empty() || romFolder.empty())
		return false;

	bool hasDescriptor = false;
	for (auto& file : files.GetArray())
	{
		std::string category = Utils::String::toLower(Json::str(file, "category"));
		if (NOT_PLAYABLE.find(category) != NOT_PLAYABLE.cend())
			continue;   // manuals, walkthroughs, patches...

		// Path inside the game folder: <rom folder>/<sub folders>/<file>
		std::string full = Json::str(file, "full_path");
		std::string path = Utils::String::startsWith(full, romFolder + "/") ? full.substr(romFolder.size() + 1) : Json::str(file, "file_name");

		CatalogRecord::Part p;
		p.id = (int)Json::integer(file, "id", 0);
		p.path = path;
		p.size = Json::integer(file, "file_size_bytes", 0);

		if (p.id <= 0 || !safeRelativePath(p.path))
			return false;

		if (firstFile == nullptr)
			firstFile = &file;

		hasDescriptor = hasDescriptor || DESCRIPTOR_EXTENSIONS.count(lowerExtension(p.path)) > 0;
		r.parts.push_back(p);
	}

	if (r.parts.empty())
		return false;

	// A : every file is something the system loads (raw tracks count when a sheet describes them)
	bool discsOnly = true;
	for (auto& p : r.parts)
	{
		std::string ext = lowerExtension(p.path);
		if (ext != ".m3u" && extensions.count(ext) == 0 && !(hasDescriptor && COMPANION_EXTENSIONS.count(ext) > 0))
			discsOnly = false;
	}

	if (discsOnly && extensions.count(".m3u") > 0)
	{
		r.kind = "m3u";
		r.folderName = name;
		r.fileName = name + ".m3u";
		r.discs = playlist(r.parts);
		return !r.discs.empty();
	}

	// B : the game is a folder <name>.<ext>, for systems that use that
	auto folder = FOLDER_EXTENSIONS.find(r.system);
	if (folder != FOLDER_EXTENSIONS.cend())
	{
		std::string ext;
		for (auto& candidate : folder->second)
		{
			if (extensions.count(candidate) == 0)
				continue;   // not accepted by this ES

			if (lowerExtension(name) == candidate)
			{
				ext = candidate;   // already named so on the server
				break;
			}

			if (ext.empty())
				ext = candidate;
		}

		if (!ext.empty())
		{
			r.kind = "folder";
			r.fileName = lowerExtension(name) == ext ? name : name + ext;
			r.folderName = r.fileName;
			return true;
		}
	}

	// Switch: a game with its update / DLC beside it at the top of its folder. The files carry their
	// title id ("[0100FF500E34A000]"): the base game's ends in 000 (updates 800, DLC others). Exactly
	// one base game: it is the game (its updates and DLC stay in RomM).
	static const std::regex titleId("\\[(0100[0-9A-Fa-f]{12})\\]");
	const CatalogRecord::Part* base = nullptr;
	int bases = 0;

	for (auto& p : r.parts)
	{
		std::smatch m;
		std::string fileName = Utils::FileSystem::getFileName(p.path);
		if (extensions.count(lowerExtension(p.path)) == 0 || !std::regex_search(fileName, m, titleId))
			continue;

		std::string id = Utils::String::toLower(m[1].str());
		if (Utils::String::endsWith(id, "000"))
		{
			base = &p;
			bases++;
		}
	}

	if (bases == 1)
	{
		const CatalogRecord::Part single = *base;
		r.parts.clear();
		r.kind.clear();
		r.fileId = single.id;
		r.fileName = Utils::FileSystem::getFileName(single.path);
		r.size = single.size;

		for (auto& file : files.GetArray())
			if ((int)Json::integer(file, "id", 0) == single.id)
				firstFile = &file;

		return true;
	}

	// C : one sheet the system loads at the top, every other file one of its tracks: the sheet is the
	// game, its tracks beside it in the system folder (as cue + bin games are usually kept)
	const CatalogRecord::Part* sheet = nullptr;
	int sheets = 0;
	bool tracksOnly = true;

	for (auto& p : r.parts)
	{
		std::string ext = lowerExtension(p.path);
		if (DESCRIPTOR_EXTENSIONS.count(ext) > 0 && extensions.count(ext) > 0 && p.path.find('/') == std::string::npos)
		{
			sheet = &p;
			sheets++;
		}
		else if (COMPANION_EXTENSIONS.count(ext) == 0)
			tracksOnly = false;
	}

	if (sheets == 1 && tracksOnly)
	{
		r.kind = "sheet";
		r.fileName = Utils::FileSystem::getFileName(sheet->path);
		r.folderName = Utils::FileSystem::getStem(r.fileName);   // where it is downloaded first

		for (auto& file : files.GetArray())
			if ((int)Json::integer(file, "id", 0) == sheet->id)
				firstFile = &file;

		return true;
	}

	return false;
}

static bool toRecord(const rapidjson::Value& rom, const std::map<int, std::string>& mapping, CatalogRecord& r, long long& updatedEpoch)
{
	r.romId = (int)Json::integer(rom, "id", 0);
	r.platformId = (int)Json::integer(rom, "platform_id", 0);
	r.updatedAt = Json::str(rom, "updated_at");
	updatedEpoch = parseIsoUtc(r.updatedAt);

	if (r.romId <= 0)
		return false;

	auto system = mapping.find(r.platformId);
	if (system == mapping.cend())
		return false;

	r.system = system->second;

	if (Json::boolean(rom, "missing_from_fs", false) || !Json::boolean(rom, "has_file_on_disk", true))
		return false;

	auto files = rom.FindMember("files");
	if (files == rom.MemberEnd() || !files->value.IsArray() || files->value.Size() == 0)
		return false;

	const rapidjson::Value* chosen = nullptr;
	bool psn = false;

#ifdef BATOCERA
	psn = r.system == "ps3" && buildPsn(rom, files->value, r, chosen);
#endif

	// Multi-file games: a playlist, a folder game or a sheet with its tracks (A / B / C), else not shown
	if (!psn && Json::boolean(rom, "has_multiple_files", false))
	{
		if (!buildMultiFile(rom, files->value, r, chosen) || chosen == nullptr)
		{
			LOG(LogInfo) << "RomM: " << Json::str(rom, "fs_name") << " (" << r.system << "): multi-file game this system cannot show, skipped";
			return false;
		}
	}

	// The file a player would launch: the first one not categorized as an extra
	for (auto& file : files->value.GetArray())
	{
		if (chosen != nullptr)
			break;

		std::string category = Utils::String::toLower(Json::str(file, "category"));
		if (NOT_PLAYABLE.find(category) == NOT_PLAYABLE.cend())
		{
			chosen = &file;
			break;
		}
	}

	if (chosen == nullptr)
		chosen = &files->value[0];

	r.fileId = (int)Json::integer(*chosen, "id", 0);

	// RetroAchievements (RomM computes the hash with RAHasher, as rcheevos does in ES).
	// ES stores the hash uppercase (FileData::checkCheevosHash).
	long long raId = Json::integer(rom, "ra_id", 0);
	r.cheevosId = raId > 0 ? (int)raId : 0;

	std::string raHash = Json::str(*chosen, "ra_hash");
	if (raHash.empty())
		raHash = Json::str(rom, "ra_hash");

	r.cheevosHash = Utils::String::toUpper(raHash);

	if (r.kind.empty())
	{
		r.fileName = Utils::FileSystem::getFileName(Json::str(*chosen, "file_name"));
		r.size = Json::integer(*chosen, "file_size_bytes", Json::integer(rom, "fs_size_bytes", 0));
	}
	else
	{
		// Multi-file games: their files. A disc game with add-ons: its image, then the add-ons.
		r.size = r.kind == "ps3addons" ? Json::integer(*chosen, "file_size_bytes", 0) : 0;
		for (auto& p : r.parts)
			r.size += p.size;
	}

	if (r.fileId <= 0 || r.fileName.empty())
		return false;

#ifdef BATOCERA
	if (r.system == "switch" && r.kind.empty())
		addSwitchAddons(files->value, r);
#endif

	r.name = Json::str(rom, "name");
	if (r.name.empty())
		r.name = Json::str(rom, "fs_name_no_ext");

	r.desc = Json::str(rom, "summary");

	auto meta = rom.FindMember("metadatum");
	if (meta != rom.MemberEnd() && meta->value.IsObject())
	{
		const rapidjson::Value& md = meta->value;

		r.genre = Json::join(md, "genres");
		r.developer = Json::join(md, "developers");
		r.publisher = Json::join(md, "publishers");

		if (r.developer.empty())
		{
			auto companies = md.FindMember("companies");
			if (companies != md.MemberEnd() && companies->value.IsArray() && companies->value.Size() > 0 && companies->value[0].IsString())
				r.developer = companies->value[0].GetString();
		}

		r.players = Json::str(md, "player_count");
		r.releaseDate = formatEsDate(Json::integer(md, "first_release_date", 0));

		double rating = Json::number(md, "average_rating", -1);
		if (rating > 0)
		{
			// RomM ratings are 0-100 (IGDB scale), ES uses 0-1
			rating = std::min(1.0, std::max(0.0, rating / 100.0));
			char buf[16];
			snprintf(buf, sizeof(buf), "%.2f", rating);
			r.rating = buf;
		}
	}

	// Documents (ES shows PDF manuals, PDF/image maps). Uploaded ones are files of the rom (categories
	// manual / walkthrough), downloaded by id through the content endpoint.
	auto isPdf = [](const std::string& name)
	{ return Utils::String::toLower(Utils::FileSystem::getExtension(name.substr(0, name.find('?')))) == ".pdf"; };
	auto documentUrl = [&r](const rapidjson::Value& file)
	{
		return "/api/roms/" + std::to_string(r.romId) + "/content/" + HttpReq::urlEncode(Json::str(file, "file_name")) +
		    "?file_ids=" + std::to_string(Json::integer(file, "id", 0));
	};

	for (auto& file : files->value.GetArray())
	{
		std::string category = Utils::String::toLower(Json::str(file, "category"));
		std::string name = Json::str(file, "file_name");
		if (!isPdf(name) || Json::integer(file, "id", 0) <= 0)
			continue;

		const size_t iManual = mediaIndex(Media::Manual), iWalk = mediaIndex(Media::Walkthrough);

		if (category == "manual" && r.mediaUrl[iManual].empty())   // the manual chosen by the user wins over the scraped one
		{
			r.mediaUrl[iManual] = documentUrl(file);
			r.mediaFile[iManual] = std::to_string(r.romId) + ".pdf";
		}
		else if (category == "walkthrough" && r.mediaUrl[iWalk].empty())
		{
			r.mediaUrl[iWalk] = documentUrl(file);
			r.mediaFile[iWalk] = std::to_string(r.romId) + ".pdf";
		}
	}

	// Static resources of RomM (/assets/romm/resources/...): file named <rom id><extension> in the cache
	auto setResource = [&r](Media type, const std::string& url, const std::string& defaultExt)
	{
		size_t i = mediaIndex(type);
		if (!r.mediaUrl[i].empty() || coverPath(url).empty())
			return;

		r.mediaUrl[i] = url;
		r.mediaFile[i] = std::to_string(r.romId) + mediaExtension(url, defaultExt);
	};

	std::string manual = Json::str(rom, "path_manual");
	if (isPdf(manual))
		setResource(Media::Manual, manual, ".pdf");

	setResource(Media::Cover, Json::str(rom, "path_cover_small"), ".png");

	// ScreenScraper media stored by RomM (when it scraped them), marquee also from an imported gamelist
	auto ss = rom.FindMember("ss_metadata");
	auto gamelist = rom.FindMember("gamelist_metadata");
	const bool hasSs = ss != rom.MemberEnd() && ss->value.IsObject();
	const bool hasGamelist = gamelist != rom.MemberEnd() && gamelist->value.IsObject();

	if (hasSs)
	{
		setResource(Media::Marquee, Json::str(ss->value, "marquee_path"), ".png");
		setResource(Media::Bezel, Json::str(ss->value, "bezel_path"), ".png");
	}

	if (hasGamelist)
		setResource(Media::Marquee, Json::str(gamelist->value, "marquee_path"), ".png");

	// More ScreenScraper media, else those of an imported gamelist (setResource keeps the first found)
	const struct
	{
		Media type;
		const char* field;
	} more[] = {
		{ Media::Box, "box2d_path" },
		{ Media::BoxBack, "box2d_back_path" },
		{ Media::Box3d, "box3d_path" },
		{ Media::FanArt, "fanart_path" },
		{ Media::TitleShot, "title_screen_path" },
		{ Media::Wheel, "logo_path" },
		{ Media::Mix, "miximage_path" },
		{ Media::MixV2, "miximage_v2_path" },
		{ Media::Cartridge, "physical_path" },
		{ Media::BoxSide, "box2d_side_path" },
	};

	for (auto& item : more)
	{
		if (hasSs)
			setResource(item.type, Json::str(ss->value, item.field), ".png");

		if (hasGamelist)
			setResource(item.type, Json::str(gamelist->value, item.field), ".png");
	}

	// RomM already picks the video among its sources (ScreenScraper, gamelist, LaunchBox); else the
	// ScreenScraper normalized one
	setResource(Media::Video, Json::str(rom, "path_video"), ".mp4");
	if (hasSs)
		setResource(Media::Video, Json::str(ss->value, "video_normalized_path"), ".mp4");

	// Only as the image shown: the large cover, the first screenshot
	setResource(Media::CoverLarge, Json::str(rom, "path_cover_large"), ".png");
	{
		auto shots = rom.FindMember("merged_screenshots");
		if (shots != rom.MemberEnd() && shots->value.IsArray() && shots->value.Size() > 0 && shots->value[0].IsString())
			setResource(Media::Screenshot, shots->value[0].GetString(), ".png");
	}

	// No cover: the image ES presents comes from the large cover, a screenshot, the title screen,
	// the mix image or the box front, whichever exists first (setResource keeps the first found)
	setResource(Media::Cover, Json::str(rom, "path_cover_large"), ".png");

	auto screenshots = rom.FindMember("merged_screenshots");
	if (screenshots != rom.MemberEnd() && screenshots->value.IsArray() && screenshots->value.Size() > 0 && screenshots->value[0].IsString())
		setResource(Media::Cover, screenshots->value[0].GetString(), ".png");

	for (auto field : { "title_screen_path", "miximage_path", "miximage_v2_path", "box2d_path" })
	{
		if (hasSs)
			setResource(Media::Cover, Json::str(ss->value, field), ".png");

		if (hasGamelist)
			setResource(Media::Cover, Json::str(gamelist->value, field), ".png");
	}

	return true;
}
void RommSync::setStatus(const std::string& status)
{
	std::unique_lock<std::mutex> lock(sMutex);
	sStatus = status;
}

std::string RommSync::getStatus()
{
	std::unique_lock<std::mutex> lock(sMutex);
	return sStatus;
}

void RommSync::notify(const std::string& message)
{
	Window* window = sWindow;
	if (window == nullptr)
		return;

	window->postToUiThread([window, message]
	    { window->displayNotificationMessage(message); });
}

void RommSync::start(Window* window)
{
	sWindow = window;

	if (RommConfig::load().isUsable())
		requestSync(false);
	else
		setStatus(_("NOT CONFIGURED"));
}

void RommSync::stop()
{
	sCancel = true;

	if (sThread.joinable())
		sThread.join();

	sWindow = nullptr;
}

void RommSync::cancel()
{
	sCancel = true;
}

bool RommSync::requestSync(bool full)
{
	bool expected = false;
	if (!sRunning.compare_exchange_strong(expected, true))
		return false;

	// A previous run has finished (sRunning was false): reap its thread before replacing it.
	if (sThread.joinable())
		sThread.join();

	sCancel = false;
	setStatus(_("SYNCHRONIZING..."));
	sThread = std::thread(&RommSync::run, full);
	return true;
}

void RommSync::run(bool full)
{
	struct RunningGuard
	{
		std::atomic<bool>& flag;
		~RunningGuard()
		{
			flag = false;
		}
	} runningGuard{ sRunning };

	(void)full;

	lowerThreadPriority();

	RommConfig config = RommConfig::load();
	if (!config.isUsable())
	{
		setStatus(_("NOT CONFIGURED"));
		return;
	}

	const std::string baseUrl = config.baseUrl();
	RommClient client(config);

	// 1. Platforms. At startup the network may not be up yet: retry for a few seconds.
	HttpResult res;
	for (int attempt = 0; attempt < 6 && !sCancel; attempt++)
	{
		res = client.get("/api/platforms", &sCancel);
		if (res.ok() || res.unauthorized() || res.cancelled)
			break;

		for (int w = 0; w < 10 && !sCancel; w++)
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	if (sCancel)
	{
		setStatus(_("SYNCHRONIZATION CANCELLED"));
		return;
	}

	if (!res.ok())
	{
		setStatus(res.unauthorized() ? _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN")
		                             : std::string(_("SERVER UNREACHABLE")) + " (" + errorDetail(res) + ")");
		return;
	}

	rapidjson::Document platforms;
	platforms.Parse(res.body.c_str());
	if (platforms.HasParseError() || !platforms.IsArray())
	{
		setStatus(_("INVALID SERVER RESPONSE"));
		return;
	}

	// 2. Server-side platform bindings (optional)
	std::map<std::string, std::string> bindings;
	HttpResult cfg = client.get("/api/config", &sCancel);
	if (cfg.ok())
	{
		rapidjson::Document doc;
		doc.Parse(cfg.body.c_str());
		if (!doc.HasParseError() && doc.IsObject())
		{
			auto it = doc.FindMember("PLATFORMS_BINDING");
			if (it != doc.MemberEnd() && it->value.IsObject())
			{
				for (auto m = it->value.MemberBegin(); m != it->value.MemberEnd(); ++m)
					if (m->value.IsString())
						bindings[m->name.GetString()] = m->value.GetString();
			}
		}
	}

	// 3. Map RomM platforms to ES systems
	std::set<std::string> esSystems = RommCatalog::getDefinedSystems();
	if (esSystems.empty())
	{
		setStatus(_("NO EMULATIONSTATION SYSTEM CONFIGURED"));
		return;
	}

	std::map<int, std::string> mapping;
	std::vector<int> platformsToFetch;

	for (auto& p : platforms.GetArray())
	{
		int id = (int)Json::integer(p, "id", 0);
		std::string system = mapPlatformToSystem(Json::str(p, "slug"), Json::str(p, "fs_slug"), bindings, esSystems);

		if (id <= 0 || system.empty())
		{
			if (id > 0 && Json::integer(p, "rom_count", 0) > 0)
				LOG(LogInfo) << "RomM: platform " << Json::str(p, "slug") << " has no matching system, skipped";

			continue;
		}

		mapping[id] = system;

		if (Json::integer(p, "rom_count", 0) > 0)
			platformsToFetch.push_back(id);
	}

	if (!platforms.Empty() && mapping.empty())
	{
		setStatus(_("NO MATCHING EMULATIONSTATION SYSTEM"));
		return;
	}

	// 4. Previous snapshot, for the change notification
	const std::string cacheDir = getServerCacheDir(baseUrl);
	const std::string libraryDir = getLibraryDir(baseUrl);
	const std::string statePath = cacheDir + "/state.json";

	std::unordered_map<int, CatalogRecord> previous;
	if (Utils::FileSystem::isDirectory(libraryDir))
	{
		for (auto file : Utils::FileSystem::getDirContent(libraryDir, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;

			std::vector<CatalogRecord> records;
			readSnapshotFile(file, records);
			for (auto& r : records)
				previous[r.romId] = r;
		}
	}

	// 5. Fetch the library
	std::unordered_map<int, CatalogRecord> records;
	std::mutex recordsMutex;
	std::atomic<int> received(0);
	std::atomic<bool> failed(false);
	std::atomic<bool> stopFetch(false);
	std::atomic<long long> maxUpdated(-1);
	std::mutex errorMutex;
	std::string lastError;

	auto fetchPlatform = [&](int platformId)
	{
		int offset = 0;
		int pageSize = PAGE_SIZE;

		while (!sCancel && !stopFetch)
		{
			waitWhileGameRunning(sCancel);
			if (sCancel || stopFetch)
				return;

			std::string query = "/api/roms?platform_ids=" + std::to_string(platformId) +
			    "&order_by=id&order_dir=asc&limit=" + std::to_string(pageSize) + "&offset=" + std::to_string(offset) +
			    "&with_files=true&with_char_index=false&with_filter_values=false&with_rom_id_index=false";

			HttpResult page;
			for (int attempt = 0; attempt < 3 && !sCancel; attempt++)
			{
				page = client.get(query, &sCancel);
				if (page.ok() || page.cancelled || page.unauthorized())
					break;

				for (int w = 0; w < 10 && !sCancel; w++)
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
			}

			if (sCancel)
				return;

			if (!page.ok())
			{
				std::unique_lock<std::mutex> lock(errorMutex);
				lastError = errorDetail(page);
				failed = true;
				stopFetch = true;
				return;
			}

			rapidjson::Document doc;
			doc.Parse(page.body.c_str());
			if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("items") || !doc["items"].IsArray())
			{
				std::unique_lock<std::mutex> lock(errorMutex);
				lastError = "invalid server response";
				failed = true;
				stopFetch = true;
				return;
			}

			const rapidjson::Value& items = doc["items"];
			int count = (int)items.Size();

			{
				std::unique_lock<std::mutex> lock(recordsMutex);

				for (auto& rom : items.GetArray())
				{
					CatalogRecord r;
					long long updated = -1;
					if (toRecord(rom, mapping, r, updated))
						records[r.romId] = r;

					if (updated > maxUpdated)
						maxUpdated = updated;
				}

				received += count;
			}

			setStatus(std::string(_("SYNCHRONIZING...")) + " " + std::to_string(received.load()));

			long long total = Json::integer(doc, "total", -1);
			offset += count;

			if (count == 0 || (total >= 0 ? offset >= total : count < pageSize))
				return;
		}
	};

	if (!platformsToFetch.empty())
	{
		runInBackground(platformsToFetch.size(), backgroundWorkers(), [&](size_t i)
		    { fetchPlatform(platformsToFetch[i]); }, stopFetch);
	}

	if (sCancel)
	{
		setStatus(_("SYNCHRONIZATION CANCELLED"));
		return;
	}

	if (failed)
	{
		std::string error;
		{
			std::unique_lock<std::mutex> lock(errorMutex);
			error = lastError;
		}

		setStatus(std::string(_("SYNC FAILED")) + " (" + error + ")");
		return;
	}

	// 6. Write one snapshot per system, and remove systems that no longer have games
	std::map<std::string, std::vector<CatalogRecord>> bySystem;
	for (auto& item : records)
		if (!item.second.system.empty())
			bySystem[item.second.system].push_back(item.second);

	Utils::FileSystem::createDirectory(libraryDir);

	bool writeOk = true;
	std::set<std::string> written;
	for (auto& system : bySystem)
	{
		if (!writeSnapshotFile(libraryDir + "/" + system.first + ".xml", system.first, system.second))
		{
			writeOk = false;
			break;
		}

		written.insert(system.first);
	}

	if (!writeOk)
	{
		setStatus(_("UNABLE TO WRITE THE LIBRARY SNAPSHOT"));
		return;
	}

	for (auto file : Utils::FileSystem::getDirContent(libraryDir, false, false))
	{
		if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
			continue;

		if (written.find(Utils::FileSystem::getStem(file)) == written.cend())
			Utils::FileSystem::removeFile(file);
	}

	// 7. Collections (regular and smart), resolved to ES system + file name
	bool collectionsChanged = false;
	{
		std::unordered_map<int, std::pair<std::string, std::string>> romFiles;
		for (auto& r : records)
			romFiles[r.first] = std::make_pair(r.second.system, r.second.fileName);

		std::vector<RommCollection> collections;
		bool collectionsOk = true;

		// Our user id, to recognize our own favorites collection (others may be public)
		long long myUserId = -1;
		{
			HttpResult me = client.get("/api/users/me", &sCancel);
			if (me.ok())
			{
				rapidjson::Document doc;
				doc.Parse(me.body.c_str());
				if (!doc.HasParseError() && doc.IsObject())
					myUserId = Json::integer(doc, "id", -1);
			}
		}

		const char* const endpoints[] = { "/api/collections", "/api/collections/smart" };
		for (int kind = 0; kind < 2 && collectionsOk && !sCancel; kind++)
		{
			bool smart = (kind == 1);

			HttpResult res = client.get(endpoints[kind], &sCancel);
			if (!res.ok())
			{
				if (smart && res.status == 404)
					continue;   // server without smart collections

				collectionsOk = false;
				break;
			}

			rapidjson::Document doc;
			doc.Parse(res.body.c_str());
			if (doc.HasParseError() || !doc.IsArray())
			{
				collectionsOk = false;
				break;
			}

			for (auto& item : doc.GetArray())
			{
				long long id = Json::integer(item, "id", 0);
				if (id <= 0)
					continue;

				RommCollection c;
				c.key = std::string(smart ? "s" : "c") + std::to_string(id);
				c.smart = smart;
				c.name = Json::str(item, "name");
				c.updatedAt = Json::str(item, "updated_at");
				c.favorite = !smart && myUserId >= 0 && Json::boolean(item, "is_favorite", false) && Json::integer(item, "user_id", -2) == myUserId;
				c.owner = Json::str(item, "owner_username");
				// Unknown user id (/api/users/me failed): label nothing rather than everything
				c.mine = myUserId < 0 || Json::integer(item, "user_id", myUserId) == myUserId;

				auto ids = item.FindMember("rom_ids");
				if (ids != item.MemberEnd() && ids->value.IsArray())
				{
					for (auto& v : ids->value.GetArray())
					{
						if (!v.IsInt())
							continue;

						auto game = romFiles.find(v.GetInt());
						if (game != romFiles.cend())   // only games ES can show
							c.games.push_back(game->second);
					}
				}

				std::sort(c.games.begin(), c.games.end());
				collections.push_back(c);
			}
		}

		if (collectionsOk && !sCancel)
		{
			Utils::FileSystem::createDirectory(cacheDir);

			std::string path = getCollectionsSnapshotPath(baseUrl);
			std::string before = Utils::FileSystem::exists(path, false) ? Utils::FileSystem::readAllText(path) : "";

			writeCollectionsSnapshot(path, collections);
			collectionsChanged = Utils::FileSystem::readAllText(path) != before;

			LOG(LogInfo) << "RomM: " << collections.size() << " collections on the server";
		}
		else if (!sCancel)
		{
			LOG(LogWarning) << "RomM: unable to read collections, keeping the previous ones";
		}
	}

	// 7b. Firmware (BIOS files offered at launch). One request for every platform.
	if (!sCancel)
	{
		HttpResult fw = client.get("/api/firmware", &sCancel);
		if (fw.ok())
		{
			rapidjson::Document doc;
			doc.Parse(fw.body.c_str());
			if (!doc.HasParseError() && doc.IsArray())
			{
				std::vector<FirmwareRecord> firmware;
				for (auto& item : doc.GetArray())
				{
					if (Json::boolean(item, "missing_from_fs", false))
						continue;

					FirmwareRecord f;
					f.id = (int)Json::integer(item, "id", 0);
					f.platformId = (int)Json::integer(item, "platform_id", 0);
					f.fileName = Utils::FileSystem::getFileName(Json::str(item, "file_name"));
					f.md5 = Utils::String::toLower(Json::str(item, "md5_hash"));
					f.size = Json::integer(item, "file_size_bytes", 0);

					auto sys = mapping.find(f.platformId);
					if (sys != mapping.cend())
						f.system = sys->second;

					if (f.id > 0 && !f.fileName.empty())
						firmware.push_back(f);
				}

				writeFirmwareSnapshot(getFirmwareSnapshotPath(baseUrl), firmware);
				LOG(LogInfo) << "RomM: " << firmware.size() << " firmware files on the server";
			}
		}
		else if (!fw.cancelled)
		{
			LOG(LogWarning) << "RomM: unable to read firmware, keeping the previous list (" << errorDetail(fw) << ")";
		}
	}

	// 8. State and change notification
	SyncState state;
	state.server = baseUrl;
	state.watermark = maxUpdated;
	state.games = (int)records.size();
	state.format = SNAPSHOT_FORMAT;
	state.lastSync = localTimeString();
	writeState(statePath, state);

	int added = 0;
	int removed = 0;
	bool mediaChangedFlag = false;

	for (auto& r : records)
	{
		auto old = previous.find(r.first);
		if (old == previous.cend())
			added++;
		else if (mediaChanged(old->second, r.second))
			mediaChangedFlag = true;
	}

	for (auto& old : previous)
		if (records.find(old.first) == records.cend())
			removed++;

	bool changed = added > 0 || removed > 0 || mediaChangedFlag || collectionsChanged;
	if (changed)
		sPendingChanges = true;

	if (changed && added + removed > 0)
	{
		notify(std::string(_("ROMM LIBRARY UPDATED")) + " (+" + std::to_string(added) + " / -" + std::to_string(removed) + ")");
	}
	else if (collectionsChanged)
	{
		notify(_("ROMM COLLECTIONS UPDATED"));
	}

	// Play sessions queued while the server could not be reached
	if (!sCancel)
		RommPlaySessions::flush();

	// 9. Media of the games not on the device, within the media cache size (RommMediaCache decides
	// what is evicted and downloaded). Shown at the next load of the game lists.
	struct MediaJob
	{
		const CatalogRecord* record;
		Media type;
	};

	std::vector<MediaJob> jobs;
	MediaPlan plan;

	if (!sCancel)
	{
		// A file replaced on the server comes with a new URL (its ts changes): drop the cached copy
		for (auto& m : allMedia())
		{
			size_t mi = mediaIndex(m.type);
			const std::string dir = getMediaCacheDir(baseUrl, m.type);
			if (!Utils::FileSystem::isDirectory(dir))
				continue;

			for (auto& r : records)
			{
				const CatalogRecord& rec = r.second;
				auto old = previous.find(r.first);
				if (!rec.mediaFile[mi].empty() && old != previous.cend() && old->second.mediaUrl[mi] != rec.mediaUrl[mi])
					Utils::FileSystem::removeFile(dir + "/" + rec.mediaFile[mi]);
			}
		}

		// The games whose media the cache may hold
		std::vector<const CatalogRecord*> games;
		std::map<std::pair<std::string, std::string>, int> romOf;   // (system, file name) -> rom id
		for (auto& r : records)
		{
			const CatalogRecord& rec = r.second;
			romOf[std::make_pair(rec.system, rec.fileName)] = rec.romId;

			if (config.hiddenSystems.find(rec.system) != config.hiddenSystems.cend() || rec.inPlaylist > 0)
				continue;   // system hidden in the RomM menu, or a disc of a playlist (the playlist's media are used)

			std::string systemPath = RommCatalog::getSystemPath(rec.system);
			if (!systemPath.empty() && Utils::FileSystem::exists(systemPath + "/" + rec.fileName, false))
				continue;   // on the device

			games.push_back(&rec);
		}

		// Pinned: the user's RomM favorites and the collections selected in COLLECTIONS
		std::set<int> pinned;
		{
			std::vector<RommCollection> collections;
			readCollectionsSnapshot(getCollectionsSnapshotPath(baseUrl), collections);

			for (auto& c : collections)
			{
				if (!c.favorite && config.collections.find(c.key) == config.collections.cend())
					continue;

				for (auto& g : c.games)
				{
					auto rom = romOf.find(g);
					if (rom != romOf.cend())
						pinned.insert(rom->second);
				}
			}
		}

		saveViewed();
		plan = planMediaCache(config, games, pinned);

		for (auto& file : plan.evict)
			Utils::FileSystem::removeFile(file);

		for (auto& item : plan.download)
			if (config.fetchesFromLibrary(item.type))
				jobs.push_back(MediaJob{ item.record, item.type });

		LOG(LogInfo) << "RomM: media cache " << (plan.usage / (1024 * 1024)) << " MB, limit "
			         << (plan.limit == ~0ULL ? std::string("none") : std::to_string(plan.limit / (1024 * 1024)) + " MB")
			         << ", " << plan.evict.size() << " evicted, " << jobs.size() << " to download";
	}

	if (!jobs.empty() && !sCancel)
	{
		int workers = backgroundWorkers();
		LOG(LogInfo) << "RomM: " << jobs.size() << " media files to download, " << workers << " in parallel";

		// The cache folders of the types to download (a new cache has none yet)
		{
			std::set<Media> types;
			for (auto& job : jobs)
				types.insert(job.type);

			for (auto type : types)
				Utils::FileSystem::createDirectory(getMediaCacheDir(baseUrl, type));
		}

		std::atomic<int> done(0), fetched(0), failures(0);
		std::atomic<unsigned long long> projected(plan.usage);
		std::atomic<bool> stopMedia(false);
		const int total = (int)jobs.size();

		runInBackground(
			jobs.size(), workers, [&](size_t k)
			{
			    const MediaJob& job = jobs[k];
			    size_t mi = mediaIndex(job.type);

			    if (sCancel)
			    {
				    stopMedia = true;
				    return;
			    }

			    if (!config.fetchesFromLibrary(job.type)) // turned off meanwhile
				    return;

			    if (projected >= plan.admit)
				    return; // the actual sizes ran past the estimates: the rest waits for the next sync

			    int n = ++done;
			    if (n == 1 || n % 10 == 0 || n == total)
				    setStatus(_("DOWNLOADING MEDIA") + " " + std::to_string(n) + "/" + std::to_string(total));

			    // Resources are static files; documents uploaded to RomM come from the content endpoint
			    const std::string& url = job.record->mediaUrl[mi];
			    std::string path = Utils::String::startsWith(url, "/api/") ? url : coverPath(url);

			    RommClient worker(config);
			    std::string dest = getMediaCacheDir(baseUrl, job.type) + "/" + job.record->mediaFile[mi];
			    HttpResult res = worker.download(path, dest, nullptr, &sCancel);

			    if (res.ok())
			    {
				    fetched++;
				    projected += Utils::FileSystem::getFileSize(dest);
			    }
			    else if (!res.cancelled && ++failures >= 20 && fetched == 0)
			    {
				    LOG(LogWarning) << "RomM: media downloads stopped, 20 failures and none downloaded";
				    stopMedia = true;
			    } },
			stopMedia);

		if (fetched > 0)
		{
			sPendingChanges = true;   // shown once the game lists are reloaded
			notify(_("ROMM MEDIA DOWNLOADED") + " (" + std::to_string(fetched.load()) + ")");
		}
	}

	// Save files and states of the installed games, in the background
	if (!sCancel && config.syncSaves)
		RommSaves::syncAllAsync();

	setStatus(std::to_string(records.size()) + " " + _("GAMES"));

	LOG(LogInfo) << "RomM: library synchronized: " << records.size() << " games, "
	             << added << " added, " << removed << " removed";
}
}   // namespace Romm
