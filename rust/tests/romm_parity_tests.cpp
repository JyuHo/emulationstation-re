// Compares the games that RomM gives, once read with the JSON of Rust, with the C++ code it replaced (reference/), on
// made-up answers. Built with the rules of Batocera too. Built with -DES_TESTS=ON, run with ctest.

#include "reference/RommPlatforms.h"
#include "reference/RommRecord.h"

#include "HttpReq.h"
#include "Log.h"
#include "romm/RommPlatforms.h"
#include "romm/RommSync.h"
#include "romm/RommUrl.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"

#include <cctype>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

// What the tested code needs from the rest of ES
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;
Log::Log(LogLevel level)
    : mLevel(level) {}
Log::~Log() = default;

std::ostringstream& Log::stream()
{
	static std::ostringstream stream;
	return stream;
}

bool Utils::FileSystem::exists(const std::string&, bool)
{
	return false;
}

std::string HttpReq::urlEncode(const std::string& text)
{
	static const char* const digits = "0123456789ABCDEF";
	std::string address;
	for (const char letter : text)
	{
		const unsigned char byte = static_cast<unsigned char>(letter);
		if ((byte < 128 && std::isalnum(byte)) || std::string("-_.~").find(letter) != std::string::npos)
			address += letter;
		else
			address += { '%', digits[byte / 16], digits[byte % 16] };
	}
	return address;
}

namespace Romm
{
	namespace
	{
		std::string writtenState;
	}

	bool writeFileAtomic(const std::string&, const std::string& content)
	{
		writtenState = content;
		return true;
	}

	std::set<std::string> RommCatalog::getSystemExtensions(const std::string& system)
	{
		static const std::map<std::string, std::set<std::string>> extensions = {
			{ "psx", { ".cue", ".chd", ".m3u", ".pbp" } },
			{ "saturn", { ".cue", ".ccd", ".chd" } },
			{ "dos", { ".pc", ".zip" } },
			{ "ps3", { ".ps3", ".iso", ".psn" } },
			{ "switch", { ".nsp", ".xci" } },
			{ "snes", { ".sfc", ".zip" } },
		};
		const auto found = extensions.find(system);
		return found == extensions.cend() ? std::set<std::string>() : found->second;
	}
}   // namespace Romm

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	// Half of the answers have wrong parts
	bool hasErrors = false;

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (hasErrors && oneIn(25))
			return "";
		return std::string("\"") + name + "\":" + (hasErrors && oneIn(40) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "500000" }) : value) + ",";
	}

	std::string object(std::string fields)
	{
		return "{" + fields + "\"end\":0}";
	}

	std::string quoted(const std::string& text)
	{
		return "\"" + text + "\"";
	}

	template <typename Item>
	std::string list(size_t most, const Item& item)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "" : ",") + item();
		return "[" + text + "]";
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	const std::map<int, std::string> systems = { { 1, "psx" }, { 2, "saturn" }, { 3, "dos" }, { 4, "ps3" }, { 5, "switch" }, { 6, "snes" }, { 7, "unknown" } };

	std::string flag()
	{
		return pick({ "true", "false" });
	}

	// The files of a game go together most of the time
	int fileSet = 0;

	std::string randomName()
	{
		switch (fileSet)
		{
		case 0:
			return pick({ "Game.cue", "Game.bin", "Game (Track 2).bin", "Game (Track 3).wav", "Game (Track 4).wav" });
		case 1:
			return pick({ "Game (Disc 1).cue", "Game (Disc 2).cue", "Game (Disc 1).bin", "Game (Disc 2).bin", "Game (CD B).chd", "Game (Disk 10 of 12).chd", "Game.m3u" });
		case 2:
			return pick({ "Game [0100FF500E34A000].nsp", "Game [0100FF500E34A800].nsp", "Game [0100FF500E34A001].nsz" });
		case 3:
			return pick({ "Game.iso", "Game.pkg", "Game (Update 2).pkg", "Game.rap" });
		default:
			return pick({ "Game (Disc 1).cue", "Game (Disc 2).cue", "Game (Disc 1).bin", "Game (Disc 2).bin", "Game (CD B).chd", "Game.cue", "Game.bin", "Game.m3u", "Game.sfc", "Game.iso", "Game.pkg", "Game (Update 2).pkg", "Game.rap", "Game [0100FF500E34A000].nsp", "Game [0100FF500E34A800].nsp", "Game [0100FF500E34A001].nsz", "RUN.BAT", "Manual.pdf", "Map \\u00e9.pdf", "../Game.sfc", "" });
		}
	}

	std::string randomText(std::initializer_list<const char*> parts)
	{
		std::string text;
		for (size_t count = generator() % 7; count > 0; --count)
			text += pick(parts);
		return text;
	}

	std::string randomFile()
	{
		static int id = 0;
		id = id % 40 + 1;
		const std::string name = oneIn(40) ? randomText({ "/", "..", ".", "a", ":", "/..", "b.c", "//", ".cue", ".PDF", "?", "\xc3\xa9" }) : randomName();
		const std::string folder = pick({ "roms/x/Game", "roms/x/Game", "roms/x/Game", "roms/x/Game/sub", "elsewhere" });
		return object(field("id", oneIn(30) ? "0" : std::to_string(id)) + field("file_name", quoted(name)) + field("full_path", quoted(folder + "/" + name)) +
		    field("file_size_bytes", pick({ "1000", "0", "734003200", "9000000000" })) +
		    field("category", pick({ "null", "null", "null", "null", "\"game\"", "\"Manual\"", "\"walkthrough\"", "\"update\"", "\"dlc\"", "\"patch\"" })) +
		    field("ra_hash", pick({ "null", "\"\"", "\"0a1b\"" })));
	}

	std::string randomPath()
	{
		if (oneIn(4))
			return quoted(randomText({ "/", "a", "roms", ".png", ".PnG", ".pdf", "?ts=1 2", "http://", "https://", "/assets/romm/resources", "/assets/romm/resources/", "%20", "\xc3\xa9", " ", "://", "." }));
		return pick({ "null", "\"\"", "\"/assets/romm/resources/roms/1/a.png?ts=2026-10-14 23:49:27\"", "\"roms/1/b.jpg\"", "\"https://example.com/c.png\"", "\"/roms/1/\\u00e9.verylong\"", "\"roms/1/video.mp4\"", "\"roms/1/manual.pdf\"" });
	}

	std::string paths(const std::initializer_list<const char*>& names)
	{
		std::string fields;
		for (const char* name : names)
			if (!oneIn(3))
				fields += field(name, randomPath());
		return fields;
	}

	std::string texts()
	{
		return list(3, []
		    { return pick({ "\"Sega\"", "\"Sonic Team\"", "\"\"", "\"A\\u0000B\"", hasErrors ? "null" : "\"RPG\"" }); });
	}

	std::string randomMetadata()
	{
		return object(field("genres", texts()) + field("developers", oneIn(2) ? "[]" : texts()) + field("publishers", texts()) + field("companies", texts()) +
		    field("player_count", pick({ "\"1-4\"", "\"1\"", "null" })) + field("first_release_date", oneIn(3) ? std::to_string(static_cast<long long>(generator() % 400000000000000ULL) - 1000000000000LL) : pick({ "null", "0", "-86400000", "677376000000", "951782400000", "1.5e12" })) +
		    field("average_rating", pick({ "null", "0", "87.456", "100", "250", "0.4", "73" })));
	}

	std::string randomPlatform()
	{
		const std::vector<const char*> usual = { "2", "1", "5", "4" };
		const size_t set = static_cast<size_t>(fileSet);
		return set < usual.size() && !oneIn(4) ? usual[set] : std::to_string(1 + generator() % 8);
	}

	std::string randomRom()
	{
		return object(field("id", std::to_string(1 + generator() % 9)) + field("platform_id", randomPlatform()) +
		    field("updated_at", pick({ "\"2026-10-16T10:11:12Z\"", "\"2026-10-16T10:11:12.123456+02:00\"", "\"2026-02-29T00:00:00-05:30\"", "\"yesterday\"" })) +
		    field("missing_from_fs", oneIn(15) ? "true" : "false") + (oneIn(3) ? "" : field("has_file_on_disk", oneIn(15) ? "false" : "true")) +
		    field("has_multiple_files", flag()) + field("files", list(6, randomFile)) + field("ra_id", pick({ "null", "0", "1234" })) + field("ra_hash", pick({ "null", "\"ff00\"" })) +
		    field("fs_name", pick({ "\"Game\"", "\"Game.pc\"", "\"Game.pkg\"", "\"Game.ps3\"", "\"\"" })) + field("full_path", "\"roms/x/Game\"") + field("fs_name_no_ext", "\"Game\"") +
		    field("fs_size_bytes", "1234") + field("name", pick({ "null", "\"\"", "\"Sonic \\u00e9\"" })) + field("summary", pick({ "null", "\"Two\\nlines\"" })) +
		    (oneIn(5) ? "" : field("metadatum", randomMetadata())) +
		    paths({ "path_manual", "path_cover_small", "path_cover_large", "path_video" }) +
		    (oneIn(3) ? "" : field("ss_metadata", object(paths({ "marquee_path", "bezel_path", "box2d_path", "box2d_back_path", "box3d_path", "fanart_path", "title_screen_path", "logo_path", "miximage_path", "miximage_v2_path", "physical_path", "box2d_side_path", "video_normalized_path" })))) +
		    (oneIn(3) ? "" : field("gamelist_metadata", object(paths({ "marquee_path", "box2d_path", "box3d_path", "fanart_path", "title_screen_path", "logo_path", "miximage_path", "physical_path" })))) +
		    (oneIn(3) ? "" : field("merged_screenshots", list(2, randomPath))));
	}

	void add(std::string& text, const std::string& value)
	{
		text += value + "|";
	}

	void add(std::string& text, long long value)
	{
		text += std::to_string(value) + "|";
	}

	std::string describe(const Romm::CatalogRecord& game)
	{
		std::string text;
		for (const long long value : { static_cast<long long>(game.romId), static_cast<long long>(game.platformId), static_cast<long long>(game.fileId), game.size, static_cast<long long>(game.inPlaylist), static_cast<long long>(game.cheevosId) })
			add(text, value);
		for (const std::string* value : { &game.system, &game.fileName, &game.updatedAt, &game.kind, &game.folderName, &game.cheevosHash, &game.name, &game.desc, &game.releaseDate, &game.developer, &game.publisher, &game.genre, &game.players, &game.rating })
			add(text, *value);
		for (const Romm::CatalogRecord::Part& part : game.parts)
		{
			add(text, static_cast<long long>(part.id));
			add(text, part.path);
			add(text, part.size);
		}
		for (const std::string& disc : game.discs)
			add(text, disc);
		for (size_t i = 0; i < static_cast<size_t>(Romm::Media::Count); ++i)
		{
			add(text, game.mediaUrl[i]);
			add(text, game.mediaFile[i]);
			add(text, game.mediaSize[i]);
		}
		return text;
	}

	struct Counts
	{
		std::map<std::string, size_t> kinds;
		size_t hidden = 0;
		size_t stopped = 0;
	};

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		fileSet = static_cast<int>(generator() % 8);
		const std::string json = damaged(randomRom());
		static const Romm::StoredMedia storedMedia = { { "roms/1/a.png", 12 }, { "roms/1/video.mp4", 34 } };
		const Romm::StoredMedia* stored = oneIn(3) ? &storedMedia : nullptr;

		Utils::Json::Document document;
		rapidjson::Document oldDocument;
		oldDocument.Parse(json.c_str());
		const bool isRead = document.parse(json);
		CHECK(isRead == !oldDocument.HasParseError(), json);
		if (!isRead || oldDocument.HasParseError())
			return;

		Romm::CatalogRecord game;
		Romm::CatalogRecord old;
		long long updated = -1;
		long long oldUpdated = -1;
		const bool isShown = Romm::toRecord(document.root(), systems, game, updated, stored);
		try
		{
			CHECK(isShown == Romm::Old::toRecord(oldDocument, systems, old, oldUpdated, stored), json);
			// nothing reads the record of a game that is not shown
			CHECK(!isShown || describe(game) == describe(old), json);
			// only Rust refuses a damaged date
			CHECK(hasErrors || updated == oldUpdated, json);
			if (isShown)
				++counts.kinds[game.kind];
			else
				++counts.hidden;
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	void testFields()
	{
		Utils::Json::Document document;
		document.parse(R"({"big":9223372036854775807,"huge":1e300,"unsigned":18446744073709551615,"half":-2.9,"text":"7","id":4294967297,"list":[1,"a","b"],"none":null})");
		const Utils::Json::Value root = document.root();
		CHECK(Romm::Json::integer(root, "big", 5) == 9223372036854775807LL, "big");
		CHECK(Romm::Json::integer(root, "huge", 5) == 5, "huge");
		CHECK(Romm::Json::integer(root, "unsigned", 5) == 5, "unsigned");
		CHECK(Romm::Json::integer(root, "half", 5) == -2, "half");
		CHECK(Romm::Json::integer(root, "text", 5) == 5, "text");
		CHECK(Romm::Json::smallInteger(root, "id", 5) == 5, "id");
		CHECK(Romm::Json::join(root, "list", ",") == "a,b" && Romm::Json::first(root, "list").empty(), "list");
		CHECK(Romm::Json::str(root["none"]["deeper"], "key").empty(), "none");
	}

	std::string randomDate()
	{
		char date[64];
		const auto below = [](int count)
		{ return static_cast<int>(generator() % count); };
		std::snprintf(date, sizeof(date), "%04d-%02d-%02dT%02d:%02d:%02d", below(10000), below(14), below(33), below(26), below(62), below(62));
		std::string text = date + pick({ "", "Z", ".123456", ".5Z" }) + pick({ "", "+02:00", "-05:30", "+2:0", "+0230" });
		if (oneIn(10))
			text.erase(generator() % text.size());
		return text;
	}

	void compareTexts()
	{
		const std::string url = randomText({ "/", "a", "roms", ".png", ".PnG", "?ts=1 2", "http://", "https://", "/assets/romm/resources", "/assets/romm/resources/", "%20", "\xc3\xa9", " ", "://", "." });
		CHECK(Romm::normalizeUrl(url) == Romm::Old::normalizeUrl(url), url);
		CHECK(Romm::coverPath(url) == Romm::Old::coverPath(url), url);
		CHECK(Romm::resourceKey(url) == Romm::Old::resourceKey(url), url);

		const std::string text = randomText({ "\"", "\\", "\n", "\r", "\t", "\x01", "\x1f", "a", "\xc3\xa9", "\x7f" });
		CHECK(Romm::Json::escape(text) == Romm::Old::escape(text), text);

		const std::string date = randomDate();
		CHECK(Romm::parseIsoUtc(date) == Romm::Old::parseIsoUtc(date), date);
	}

	// The names of the discs, in the order of the playlist
	void compareDiscs()
	{
		std::string files;
		for (size_t count = 1 + generator() % 6; count > 0; --count)
			files += (files.empty() ? "" : ",") + object(field("id", "1") + field("file_name", quoted(randomText({ "Game", " ", "(", ")", "(Disc ", "(disk", "(CD", "(Disque ", "2", "10", "B", "b)", " of ", " of 3)", "1)" }) + pick({ ".cue", ".chd", ".bin", ".M3U" }))));
		const std::string json = object(field("id", "1") + field("platform_id", "1") + field("has_multiple_files", "true") + field("fs_name", "\"Game\"") + field("full_path", "\"x\"") + field("files", "[" + files + "]"));
		Utils::Json::Document document;
		document.parse(json);
		rapidjson::Document oldDocument;
		oldDocument.Parse(json.c_str());
		Romm::CatalogRecord game;
		Romm::CatalogRecord old;
		long long updated = 0;
		const bool isShown = Romm::toRecord(document.root(), systems, game, updated);
		CHECK(isShown == Romm::Old::toRecord(oldDocument, systems, old, updated), json);
		CHECK(!isShown || describe(game) == describe(old), json);
	}

	void testState()
	{
		Romm::SyncState state;
		state.server = "https://example.com";
		state.mapping = "a\"b";
		state.watermark = 12;
		state.games = 3;
		state.lastSync = "2026-12-23 10:00";
		state.format = 18;
		Romm::writeState("state.json", state);
		CHECK(Romm::writtenState == "{\n    \"version\": 1,\n    \"server\": \"https://example.com\",\n    \"mapping\": \"a\\\"b\",\n    \"watermark\": 12,\n    \"games\": 3,\n    \"last_sync\": \"2026-12-23 10:00\",\n    \"format\": 18\n}", Romm::writtenState);
	}
}   // namespace

// The system of each platform, with some of the systems of ES
static size_t comparePlatforms()
{
	std::vector<std::string> platforms = { "", "switch", "nintendo-switch", "atari-jaguar-cd", "atarijaguarcd", "mame-advmame", "fba", "laserdisc", "naomigd", "stv", "naomi", "NES", "Genesis", "\xC3\x89t\xC3\xA9", "other" };
	std::vector<std::string> systems = { "switch", "jaguarcd", "daphne", "naomi", "\xC3\xA9t\xC3\xA9", "other" };
	for (const auto& [platform, folders] : old_romm::getGroutPlatformMap())
	{
		platforms.push_back(platform);
		systems.push_back(platform);
		systems.insert(systems.end(), folders.begin(), folders.end());
	}
	size_t found = 0;
	for (int i = 0; i < 40000; ++i)
	{
		const auto any = [](const std::vector<std::string>& texts)
		{ return texts[generator() % texts.size()]; };
		const std::string platform = any(platforms);
		const std::string folder = generator() % 2 == 0 ? platform : any(platforms);
		std::map<std::string, std::string> bindings;
		if (generator() % 3 == 0)
			bindings[generator() % 4 == 0 ? any(platforms) : folder] = any(platforms);
		std::set<std::string> known;
		for (size_t count = generator() % 80; count > 0; --count)
			known.insert(any(systems));
		const std::string system = Romm::mapPlatformToSystem(platform, folder, bindings, known);
		CHECK(system == old_romm::mapPlatformToSystem(platform, folder, bindings, known), platform + " " + folder);
		found += system.empty() ? 0 : 1;
	}
	return found;
}

int main()
{
	testFields();
	testState();
	for (int i = 0; i < 50000; ++i)
		compareTexts();
	for (int i = 0; i < 10000; ++i)
		compareDiscs();
	Counts counts;
	for (int i = 0; i < 20000; ++i)
		compare(counts);
	for (const char* kind : { "", "m3u", "folder", "sheet", "psn", "ps3addons", "switchaddons" })
		CHECK(counts.kinds[kind] > 50, std::string("too few games of the kind ") + kind);
	for (const auto& [kind, count] : counts.kinds)
		std::printf("%s: %zu, ", kind.empty() ? "one file" : kind.c_str(), count);
	std::printf("%zu games not shown, %zu answers that could stop the program\n", counts.hidden, counts.stopped);
	std::printf("%zu platforms with a system\n", comparePlatforms());
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
