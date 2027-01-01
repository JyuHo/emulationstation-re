// Compares the remaining rules of the challenges and of Versus in Rust with the C++ code they
// replaced (the old algorithms are below) on made-up data, including NUL and non-UTF8 bytes.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_challenge_app.h"
#include "es_rust_versus_app.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"
#include "utils/md5.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using Utils::RustText::addItem;
using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20270101);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 25)
			std::printf("FAILED %s\n", what.c_str());
	}

	std::string bytes(const std::vector<uint8_t>& data)
	{
		return std::string(reinterpret_cast<const char*>(data.data()), data.size());
	}

	std::string randomText(int maxLength, bool weirdBytes = true)
	{
		static const std::string plain = "abcXYZ019 .,/:()[]-_'";
		std::string alphabet = plain + "\\\"\t\n";
		if (weirdBytes)
		{
			alphabet.push_back('\0');
			alphabet.push_back(static_cast<char>(0x80));
			alphabet.push_back(static_cast<char>(0xFF));
			alphabet += "\xC3\xA9";
		}
		std::string result;
		const int length = below(maxLength + 1);
		for (int i = 0; i < length; ++i)
			result += alphabet[static_cast<size_t>(below(static_cast<int>(alphabet.size())))];
		return result;
	}

	std::string jsonText(const std::string& value)
	{
		std::string out = "\"";
		for (const unsigned char byte : value)
		{
			if (byte == '"' || byte == '\\')
			{
				out += '\\';
				out += static_cast<char>(byte);
			}
			else if (byte == '\n')
				out += "\\n";
			else if (byte == '\r')
				out += "\\r";
			else if (byte == '\t')
				out += "\\t";
			else if (byte < 0x20)
			{
				char escaped[8];
				std::snprintf(escaped, sizeof(escaped), "\\u%04X", byte);
				out += escaped;
			}
			else
				out += static_cast<char>(byte);
		}
		out += '"';
		return out;
	}

	// The primitives already in Rust that the old C++ rules called: Utils::String and Utils::FileSystem.
	std::string oldTrim(const std::string& value)
	{
		return text(es_text_trim(view(value)));
	}

	std::string oldLower(std::string value)
	{
		value.resize(es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	bool oldStartsWith(const std::string& value, const std::string& start)
	{
		return es_text_starts_with(view(value), view(start));
	}

	bool oldEndsWith(const std::string& value, const std::string& end)
	{
		return es_text_ends_with(view(value), view(end));
	}

	int oldCompareIgnoreCase(const std::string& a, const std::string& b)
	{
		return es_text_compare_ignore_case(view(a), view(b));
	}

	std::string oldStem(const std::string& path)
	{
		return text(es_path_stem(view(path)));
	}

	std::string oldExtension(const std::string& path)
	{
		return text(es_path_extension(view(path), true));
	}

	std::string oldNormalizeUrl(const std::string& url)
	{
		std::string result = oldTrim(url);
		while (oldEndsWith(result, "/"))
			result.pop_back();
		const std::string lower = oldLower(result);
		for (const std::string& scheme : { "https://", "http://" })
			if (oldStartsWith(lower, scheme) && lower.size() > scheme.size())
				return result;
		return "";
	}

	std::string oldCachePath(const std::string& cacheRoot, const std::string& serverUrl)
	{
		return cacheRoot + "/challenges/" + md5(oldTrim(serverUrl)) + ".json";
	}

	std::vector<std::string> oldJsonFiles(std::vector<std::string> files)
	{
		std::sort(files.begin(), files.end());
		std::vector<std::string> selected;
		for (const std::string& file : files)
			if (oldLower(oldExtension(file)) == ".json")
				selected.push_back(file);
		return selected;
	}

	std::string oldSendBody(const std::string& key, const std::string& player, int64_t score, int64_t seconds, bool finished, int64_t time)
	{
		Utils::Json::Document document;
		const auto root = document.root();
		root.getOrAdd("key").setText(key);
		root.getOrAdd("player").setText(player);
		root.getOrAdd("score").setInteger(score);
		root.getOrAdd("seconds").setInteger(seconds);
		root.getOrAdd("finished").setBoolean(finished);
		root.getOrAdd("time").setInteger(time);
		return document.toString();
	}

	struct ChallengeList
	{
		std::vector<EsChallenge*> items;

		ChallengeList() = default;
		ChallengeList(const ChallengeList&) = delete;
		ChallengeList& operator=(const ChallengeList&) = delete;
		ChallengeList(ChallengeList&& other) noexcept : items(std::move(other.items)) {}
		ChallengeList& operator=(ChallengeList&& other) noexcept
		{
			if (this != &other)
				items = std::move(other.items);
			return *this;
		}

		~ChallengeList()
		{
			for (EsChallenge* item : items)
				es_challenge_close(item);
		}
	};

	ChallengeList readChallenges(const std::string& json)
	{
		ChallengeList list;
		std::string errors;
		es_challenges_read(view(json), &list, [](void* out, EsChallenge* challenge)
		    { static_cast<ChallengeList*>(out)->items.push_back(challenge); }, &errors, append);
		return list;
	}

	std::string dateFromToday(int offset)
	{
		using namespace std::chrono;
		const auto today = floor<days>(system_clock::now());
		const year_month_day day{ today + days{ offset } };
		char buffer[16];
		std::snprintf(buffer, sizeof(buffer), "%04d-%02u-%02u", int(day.year()), unsigned(day.month()), unsigned(day.day()));
		return buffer;
	}

	std::string challengeJson(const std::string& id, const std::string& system, const std::vector<std::string>& games, const std::vector<std::string>& hashes,
	    const std::string& start, const std::string& end)
	{
		std::string json = "{\"format\":1,\"id\":" + jsonText(id) + ",\"system\":" + jsonText(system) +
		    ",\"core\":\"gambatte\",\"games\":[";
		for (size_t i = 0; i < games.size(); ++i)
			json += (i ? "," : "") + jsonText(games[i]);
		json += "],\"md5\":[";
		for (size_t i = 0; i < hashes.size(); ++i)
			json += (i ? "," : "") + jsonText(hashes[i]);
		json += "]";
		if (!start.empty())
			json += ",\"start\":" + jsonText(start);
		if (!end.empty())
			json += ",\"end\":" + jsonText(end);
		json += ",\"score\":{\"address\":\"c0\",\"length\":1},\"playing\":{\"address\":\"c1\",\"value\":1}}";
		return json;
	}

	void testNormalizeAndCache()
	{
		const std::vector<std::string> edges = { "", "   ", "/", "http://", "https://", "HTTPS://a/b///", "http://x/", "ftp://x", " http://a\x00/b ",
			"https://\xFF\x80", "\t\r\nhttps://example.org/ \n" };
		for (const std::string& edge : edges)
		{
			std::string found;
			es_challenges_normalize_url(view(edge), &found, append);
			check(found == oldNormalizeUrl(edge), "normalizeUrl edge");
		}
		for (int i = 0; i < 5000; ++i)
		{
			const std::string url = randomText(30);
			std::string found;
			es_challenges_normalize_url(view(url), &found, append);
			check(found == oldNormalizeUrl(url), "normalizeUrl");
		}
		for (int i = 0; i < 1000; ++i)
		{
			const std::string cacheRoot = randomText(20);
			const std::string url = randomText(30);
			std::string found;
			es_challenges_cache_path(view(cacheRoot), view(url), &found, append);
			check(found == oldCachePath(cacheRoot, url), "cachePath");
		}
	}

	void testJsonFilesAndSendBody()
	{
		for (int i = 0; i < 1000; ++i)
		{
			std::vector<std::string> files;
			for (int count = below(12); count > 0; --count)
			{
				std::string file = randomText(16);
				if (below(4) != 0)
					file += (yes() ? ".json" : (yes() ? ".JSON" : ".json\x00"));
				files.push_back(file);
			}
			std::vector<EsText> views;
			for (const std::string& file : files)
				views.push_back(view(file));
			std::vector<std::string> found;
			es_challenges_json_files(views.data(), views.size(), &found, addItem);
			check(found == oldJsonFiles(files), "jsonFiles");
		}
		std::vector<std::string> none;
		es_challenges_json_files(nullptr, 0, &none, addItem);
		check(none.empty(), "jsonFiles null count 0");

		const std::vector<int64_t> numbers = { 0, 1, -1, 61, -12, 1700000000, INT64_MAX, INT64_MIN };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string key = randomText(20);
			const std::string player = randomText(20);
			const int64_t score = numbers[static_cast<size_t>(below(static_cast<int>(numbers.size())))];
			const int64_t seconds = numbers[static_cast<size_t>(below(static_cast<int>(numbers.size())))];
			const bool finished = yes();
			const int64_t time = numbers[static_cast<size_t>(below(static_cast<int>(numbers.size())))];
			std::string found;
			es_challenges_send_body(view(key), view(player), score, seconds, finished, time, &found, append);
			check(found == oldSendBody(key, player, score, seconds, finished, time), "sendBody");
		}
	}

	void testChallengeOrder()
	{
		for (int round = 0; round < 200; ++round)
		{
			const int count = below(12);
			const std::vector<std::string> ids = { "a", "b", "c", "d", "e" };
			std::string list = "[";
			for (int i = 0; i < count; ++i)
			{
				std::string start, end;
				if (yes())
				{
					const int at = below(11) - 5;
					if (at > 0)
						start = dateFromToday(at);
					else
						end = dateFromToday(at);
				}
				if (below(3) == 0)
					end = dateFromToday(below(11) - 5);
				if (!start.empty() && !end.empty())
				{
					const int first = below(6) - 5;
					start = dateFromToday(first);
					end = dateFromToday(first + below(10));
				}
				if (i)
					list += ",";
				list += challengeJson(ids[static_cast<size_t>(below(static_cast<int>(ids.size())))], "gb", { "x" }, {}, start, end);
			}
			list += "]}";
			ChallengeList challenges = readChallenges("{\"challenges\":" + list);
			if (static_cast<int>(challenges.items.size()) != count)
				continue;

			struct Entry
			{
				size_t index;
				std::string id;
				int state;
				int64_t days;
			};
			std::vector<Entry> entries;
			for (size_t i = 0; i < challenges.items.size(); ++i)
			{
				const EsChallengeInfo info = es_challenge_info(challenges.items[i]);
				int64_t days = 0;
				const int state = es_challenge_period(challenges.items[i], &days);
				entries.push_back({ i, text(info.id), state, days });
			}
			std::set<std::string> known;
			std::vector<Entry> oldOrder;
			for (const Entry& entry : entries)
				if (known.insert(entry.id).second)
					oldOrder.push_back(entry);
			std::stable_sort(oldOrder.begin(), oldOrder.end(), [](const Entry& a, const Entry& b)
			    { return std::make_tuple(a.state, a.days < 0, a.days) < std::make_tuple(b.state, b.days < 0, b.days); });

			std::vector<size_t> found(challenges.items.size());
			const size_t kept = es_challenges_order(challenges.items.data(), challenges.items.size(), found.data());
			found.resize(kept);
			std::vector<size_t> expected;
			for (const Entry& entry : oldOrder)
				expected.push_back(entry.index);
			check(found == expected, "challenges order");

			const size_t keptByFfi = es_challenges_order(challenges.items.data(), challenges.items.size(), nullptr);
			check(keptByFfi == 0, "order null out");
		}
		check(es_challenges_order(nullptr, 0, nullptr) == 0, "order empty");
		EsChallenge* nulls[1] = { nullptr };
		size_t out[1] = { 0 };
		check(es_challenges_order(nulls, 1, out) == 0, "order null item");
	}

	struct VersusList
	{
		std::vector<EsVersus*> items;

		VersusList() = default;
		VersusList(const VersusList&) = delete;
		VersusList& operator=(const VersusList&) = delete;
		VersusList(VersusList&& other) noexcept : items(std::move(other.items)) {}
		VersusList& operator=(VersusList&& other) noexcept
		{
			if (this != &other)
				items = std::move(other.items);
			return *this;
		}

		~VersusList()
		{
			for (EsVersus* item : items)
				es_versus_close(item);
		}
	};

	EsVersus* parseVersus(const std::string& json)
	{
		std::string error;
		return es_versus_read(view(json), &error, append);
	}

	std::string versusJson(const std::string& id, const std::string& name, const std::string& system, const std::string& core,
	    const std::vector<std::string>& games, bool cartridge)
	{
		std::string json = "{\"format\":1,\"mode\":\"coop\",\"id\":" + jsonText(id) + ",\"name\":" + jsonText(name) + ",\"system\":" + jsonText(system) +
		    ",\"core\":" + jsonText(core) + ",\"games\":[";
		for (size_t i = 0; i < games.size(); ++i)
			json += (i ? "," : "") + jsonText(games[i]);
		json += "]";
		if (cartridge)
			json += ",\"cartridge\":{\"name\":\"Game.md\",\"size\":9,\"crc\":\"cbf43926\"}";
		json += "}";
		return json;
	}

	struct FileModel
	{
		std::string path;
		bool remote = false;
		bool right = false;
	};

	struct SystemModel
	{
		bool root = true;
		std::vector<FileModel> files;
	};

	struct VersusModel
	{
		std::string system;
		std::vector<std::string> games;
		bool cartridge = false;
	};

	int oldKnownGame(const std::string& system, const std::vector<std::string>& names, const std::vector<VersusModel>& versus)
	{
		for (size_t index = 0; index < versus.size(); ++index)
		{
			if (versus[index].system != system)
				continue;
			for (const std::string& name : versus[index].games)
				if (std::find(names.begin(), names.end(), name) != names.end())
					return static_cast<int>(index);
		}
		return -1;
	}

	struct ChallengeModelForParity
	{
		std::string system;
		std::vector<std::string> games;
		std::vector<std::string> hashes;
	};

	std::string oldUpper(std::string value)
	{
		value.resize(es_text_upper(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	void* oldFindChallengeFile(const ChallengeModelForParity& model, const std::map<std::string, SystemModel>& systems)
	{
		const auto found = systems.find(model.system);
		if (found == systems.end() || !found->second.root)
			return nullptr;
		for (const std::string& name : model.games)
			for (const FileModel& file : found->second.files)
				if (!file.remote && oldCompareIgnoreCase(oldStem(file.path), name) == 0)
					return const_cast<FileModel*>(&file);
		return nullptr;
	}

	struct FindHostContext
	{
		std::vector<const EsVersus*> views;
		std::vector<void*> knownResults;
		std::map<std::string, SystemModel>* systems = nullptr;
		std::vector<FileModel*> files;
		int loadCalls = 0;
		int findCalls = 0;
		int listCalls = 0;
	};

	const EsVersus* const* findVersusList(void* out, size_t* count)
	{
		auto* context = static_cast<FindHostContext*>(out);
		context->loadCalls++;
		*count = context->views.size();
		return context->views.data();
	}

	void* findVersusGame(void* out, const EsVersus* versus)
	{
		auto* context = static_cast<FindHostContext*>(out);
		context->findCalls++;
		for (size_t i = 0; i < context->views.size(); ++i)
			if (context->views[i] == versus)
				return context->knownResults[i];
		return nullptr;
	}

	bool listSystemFiles(void* out, EsText system)
	{
		auto* context = static_cast<FindHostContext*>(out);
		context->listCalls++;
		const auto found = context->systems->find(text(system));
		if (found == context->systems->end() || !found->second.root)
			return false;
		context->files.clear();
		for (FileModel& file : found->second.files)
			context->files.push_back(&file);
		return true;
	}

	size_t systemFileCount(void* out)
	{
		return static_cast<FindHostContext*>(out)->files.size();
	}

	void* systemFileAt(void* out, size_t index)
	{
		const auto& files = static_cast<FindHostContext*>(out)->files;
		return index < files.size() ? files[index] : nullptr;
	}

	bool systemFileRemote(void*, void* file)
	{
		return static_cast<FileModel*>(file)->remote;
	}

	void systemFilePath(void*, void* file, void* out, EsAppend add)
	{
		const std::string& path = static_cast<FileModel*>(file)->path;
		add(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
	}

	struct VersionHostContext
	{
		std::vector<const EsVersus*> views;
		std::vector<bool> right;
		std::string md5[2];
		std::vector<bool> md5Calls;
		int loadCalls = 0;
		int rightCalls = 0;
	};

	const EsVersus* const* versionVersusList(void* out, size_t* count)
	{
		auto* context = static_cast<VersionHostContext*>(out);
		context->loadCalls++;
		*count = context->views.size();
		return context->views.data();
	}

	bool versionFilesRight(void* out, const EsVersus* versus)
	{
		auto* context = static_cast<VersionHostContext*>(out);
		context->rightCalls++;
		for (size_t i = 0; i < context->views.size(); ++i)
			if (context->views[i] == versus)
				return context->right[i];
		return false;
	}

	void versionMd5(void* out, bool inArchive, void* textOut, EsAppend add)
	{
		auto* context = static_cast<VersionHostContext*>(out);
		context->md5Calls.push_back(inArchive);
		const std::string& sum = context->md5[inArchive ? 1 : 0];
		add(textOut, reinterpret_cast<const uint8_t*>(sum.data()), sum.size());
	}

	void testChallengeGamesAndVersion()
	{
		const std::vector<std::string> systemPool = { "gb", "arcade", "snes", "megadrive", "missing" };
		const std::vector<std::string> gamePool = { "Game", "kof98", "Tetris", "Test \x80\xFF", "a\x00b" };
		const std::vector<std::string> hashPool = { "abcd", "1234", "deadbeef" };
		const std::vector<std::string> md5Pool = { "ABCD", "abcd", "1234", "DEADBEEF", "\xff", "" };

		for (int round = 0; round < 300; ++round)
		{
			std::vector<VersusModel> versusModels;
			VersusList versusList;
			const int versusCount = below(5);
			for (int i = 0; i < versusCount; ++i)
			{
				const std::string system = systemPool[static_cast<size_t>(below(static_cast<int>(systemPool.size())))];
				std::vector<std::string> games;
				for (int g = 1 + below(2); g > 0; --g)
					games.push_back(gamePool[static_cast<size_t>(below(static_cast<int>(gamePool.size())))]);
				const std::string json = versusJson("v" + std::to_string(i), "V" + std::to_string(i), system, "gambatte", games, false);
				EsVersus* versus = parseVersus(json);
				check(versus != nullptr, "parse versus for challenge");
				if (versus == nullptr)
					continue;
				versusList.items.push_back(versus);
				versusModels.push_back({ system, games, false });
			}

			FindHostContext findContext;
			for (size_t i = 0; i < versusList.items.size(); ++i)
			{
				findContext.views.push_back(versusList.items[i]);
				void* result = nullptr;
				if (yes())
					result = reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000 + i * 16));
				findContext.knownResults.push_back(result);
			}

			ChallengeModelForParity challenge;
			challenge.system = systemPool[static_cast<size_t>(below(static_cast<int>(systemPool.size())))];
			for (int g = 1 + below(3); g > 0; --g)
				challenge.games.push_back(gamePool[static_cast<size_t>(below(static_cast<int>(gamePool.size())))]);
			if (yes())
				for (int h = below(3); h > 0; --h)
					challenge.hashes.push_back(hashPool[static_cast<size_t>(below(static_cast<int>(hashPool.size())))]);

			std::map<std::string, SystemModel> systems;
			SystemModel system;
			system.root = below(5) != 0;
			for (int f = below(6); f > 0; --f)
			{
				FileModel file;
				std::string stem;
				if (below(3) != 0 && !challenge.games.empty())
				{
					stem = challenge.games[static_cast<size_t>(below(static_cast<int>(challenge.games.size())))];
					if (yes())
						stem = oldUpper(stem);
				}
				else
					stem = "Other" + std::to_string(below(5));
				file.path = "/roms/" + stem + (yes() ? ".zip" : ".bin");
				file.remote = yes();
				system.files.push_back(file);
			}
			if (below(4) != 0)
				systems[challenge.system] = system;
			findContext.systems = &systems;

			const std::string json = challengeJson("c", challenge.system, challenge.games, challenge.hashes, "", "");
			ChallengeList parsed = readChallenges(json);
			check(parsed.items.size() == 1, "parse challenge for games");
			if (parsed.items.empty())
				continue;
			EsChallenge* raw = parsed.items[0];

			EsChallengesFindHost findHost{};
			findHost.context = &findContext;
			findHost.versusList = findVersusList;
			findHost.findVersusGame = findVersusGame;
			findHost.listFiles = listSystemFiles;
			findHost.fileCount = systemFileCount;
			findHost.fileAt = systemFileAt;
			findHost.isRemote = systemFileRemote;
			findHost.filePath = systemFilePath;
			void* found = es_challenges_find_game(raw, &findHost);

			void* expected = nullptr;
			int expectedLoad = 0, expectedFind = 0, expectedList = 0;
			if (challenge.hashes.empty())
			{
				expectedLoad = 1;
				const int known = oldKnownGame(challenge.system, challenge.games, versusModels);
				if (known >= 0)
				{
					expectedFind = 1;
					expected = findContext.knownResults[static_cast<size_t>(known)];
				}
				else
				{
					expectedList = 1;
					expected = oldFindChallengeFile(challenge, systems);
				}
			}
			else
			{
				expectedList = 1;
				expected = oldFindChallengeFile(challenge, systems);
			}
			check(found == expected, "challenge findGame");
			check(findContext.loadCalls == expectedLoad, "challenge find load calls");
			check(findContext.findCalls == expectedFind, "challenge find find calls");
			check(findContext.listCalls == expectedList, "challenge find list calls");

			VersionHostContext versionContext;
			for (size_t i = 0; i < versusList.items.size(); ++i)
			{
				versionContext.views.push_back(versusList.items[i]);
				versionContext.right.push_back(yes());
			}
			versionContext.md5[0] = md5Pool[static_cast<size_t>(below(static_cast<int>(md5Pool.size())))];
			versionContext.md5[1] = md5Pool[static_cast<size_t>(below(static_cast<int>(md5Pool.size())))];

			EsChallengesVersionHost versionHost{};
			versionHost.context = &versionContext;
			versionHost.versusList = versionVersusList;
			versionHost.versusFilesRight = versionFilesRight;
			versionHost.md5 = versionMd5;
			const bool foundRight = es_challenges_is_right_version(raw, &versionHost);

			bool expectedRight = false;
			int expectedVersionLoad = 0, expectedRightCalls = 0;
			std::vector<bool> expectedMd5;
			if (challenge.hashes.empty())
			{
				expectedVersionLoad = 1;
				const int known = oldKnownGame(challenge.system, challenge.games, versusModels);
				if (known < 0)
					expectedRight = true;
				else
				{
					expectedRightCalls = 1;
					expectedRight = versionContext.right[static_cast<size_t>(known)];
				}
			}
			else
			{
				for (const bool archive : { true, false })
				{
					expectedMd5.push_back(archive);
					const std::string sum = oldLower(versionContext.md5[archive ? 1 : 0]);
					if (std::find(challenge.hashes.begin(), challenge.hashes.end(), sum) != challenge.hashes.end())
					{
						expectedRight = true;
						break;
					}
				}
			}
			check(foundRight == expectedRight, "challenge isRightVersion");
			check(versionContext.loadCalls == expectedVersionLoad, "challenge version load calls");
			check(versionContext.rightCalls == expectedRightCalls, "challenge version right calls");
			check(versionContext.md5Calls == expectedMd5, "challenge version md5 calls");
		}

		check(es_challenges_find_game(nullptr, nullptr) == nullptr, "challenge find null");
		check(!es_challenges_is_right_version(nullptr, nullptr), "challenge version null");
	}

	struct Piece
	{
		std::string text;
		bool translated;
		bool operator==(const Piece&) const = default;
	};

	void collectPiece(void* out, EsVersusPiece piece)
	{
		static_cast<std::vector<Piece>*>(out)->push_back({ text(piece.text), piece.isTranslated });
	}

	std::string mark(const std::string& value)
	{
		return std::string(1, '\x01') + value + std::string(1, '\x02');
	}

	std::string canonical(const std::vector<Piece>& pieces)
	{
		std::string out;
		for (const Piece& piece : pieces)
			out += piece.translated ? mark(piece.text) : piece.text;
		return out;
	}

	std::vector<Piece> piecesOf(const std::function<void(void*, EsVersusSay)>& call)
	{
		std::vector<Piece> pieces;
		call(&pieces, collectPiece);
		return pieces;
	}

	std::string serverPage(const std::string& chosen)
	{
		return chosen.empty() ? "https://online.emulationstation-re.org" : chosen;
	}

	std::string serverSocket(const std::string& address)
	{
		if (address.size() >= 4 && address.compare(0, 4, "http") == 0)
			return "ws" + address.substr(4);
		return address;
	}

	std::string statusMessage(int64_t status)
	{
		switch (status)
		{
		case 403:
			return "The server refuses this address for 24 hours: it received too many requests.";
		case 429:
			return "Too many searches. Wait a minute, then try again.";
		case 503:
			return "The server cannot carry more matches today. Try again tomorrow.";
		default:
			return "The server does not answer";
		}
	}

	std::string socketMessage(const std::string& reason)
	{
		const int code = reason.size() < 2 ? 0 : static_cast<uint8_t>(reason[0]) * 256 + static_cast<uint8_t>(reason[1]);
		switch (code)
		{
		case 4001:
			return statusMessage(503);
		case 4000:
		case 4002:
			return "This match already has two players.";
		case 4003:
			return "Nobody came. Start the match again.";
		default:
			return "The connection with the server was lost.";
		}
	}

	std::string refNotInstalled(bool flycast, const std::string& core)
	{
		return flycast ? mark("THIS EMULATOR IS NOT INSTALLED:") + " Flycast" : mark("THIS CORE IS NOT INSTALLED:") + " " + core;
	}

	void testServerAndMessages()
	{
		for (const std::string& chosen : { std::string(), std::string(" "), std::string("https://a"), std::string("\x00\xFF") })
		{
			std::string found;
			es_versus_server_page(view(chosen), &found, append);
			check(found == serverPage(chosen), "server page edge");
			std::string socket;
			es_versus_server_socket(view(serverPage(chosen)), &socket, append);
			check(socket == serverSocket(serverPage(chosen)), "server socket edge");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string chosen = randomText(30);
			std::string found;
			es_versus_server_page(view(chosen), &found, append);
			check(found == serverPage(chosen), "server page");
			std::string socket;
			es_versus_server_socket(view(chosen), &socket, append);
			check(socket == serverSocket(chosen), "server socket");

			const std::string reason = randomText(10);
			const EsVersusPiece explained = es_versus_socket_explain(view(reason));
			check(text(explained.text) == socketMessage(reason) && explained.isTranslated, "socket explain");
		}
		for (const int64_t status : { int64_t(0), int64_t(403), int64_t(429), int64_t(503), int64_t(-1), int64_t(1LL << 40) })
		{
			const EsVersusPiece explained = es_versus_server_explain(status);
			check(text(explained.text) == statusMessage(status) && explained.isTranslated, "server explain");
		}
		for (int i = 0; i < 500; ++i)
		{
			const bool flycast = yes();
			const std::string core = randomText(12);
			const auto found = piecesOf([&](void* out, EsVersusSay say)
			    { es_versus_not_installed(flycast, view(core), out, say); });
			check(canonical(found) == refNotInstalled(flycast, core), "not installed");
			const std::string id = randomText(12);
			const auto unknown = piecesOf([&](void* out, EsVersusSay say)
			    { es_versus_unknown_game(view(id), out, say); });
			check(canonical(unknown) == mark("This version of ES does not know the game of this match:") + " " + id, "unknown game");
			const auto cannot = piecesOf([](void* out, EsVersusSay say)
			    { es_versus_cannot_start(out, say); });
			check(canonical(cannot) == mark("THE MATCH CANNOT START."), "cannot start");
			const auto nobody = piecesOf([](void* out, EsVersusSay say)
			    { es_versus_nobody_came(out, say); });
			check(canonical(nobody) == mark("Nobody came. Start the match again."), "nobody came");

			const bool errorEmpty = yes(), cancelled = yes();
			const auto start = piecesOf([&](void* out, EsVersusSay say)
			    { es_versus_host_cannot_start(errorEmpty, out, say); });
			check((!start.empty()) == errorEmpty, "host cannot start calls");
			if (errorEmpty)
				check(canonical(start) == mark("THE MATCH CANNOT START."), "host cannot start text");
			const auto timeout = piecesOf([&](void* out, EsVersusSay say)
			    { es_versus_host_timeout(errorEmpty, cancelled, out, say); });
			const bool timeoutExpected = errorEmpty && !cancelled;
			check((!timeout.empty()) == timeoutExpected, "host timeout calls");
			if (timeoutExpected)
				check(canonical(timeout) == mark("Nobody came. Start the match again."), "host timeout text");
		}
		check(text(es_versus_host_room_address()) == "127.0.0.1", "host room address");
	}

	struct JoinHostModel
	{
		std::string advice;
		bool readOk = false;
		EsVersusPrints prints{};
		int adviceCalls = 0;
		int readCalls = 0;
	};

	void joinAdvice(void* out, void* textOut, EsAppend add)
	{
		auto* model = static_cast<JoinHostModel*>(out);
		model->adviceCalls++;
		add(textOut, reinterpret_cast<const uint8_t*>(model->advice.data()), model->advice.size());
	}

	bool joinReadPrints(void* out, EsVersusPrints* prints)
	{
		auto* model = static_cast<JoinHostModel*>(out);
		model->readCalls++;
		if (!model->readOk)
			return false;
		*prints = model->prints;
		return true;
	}

	std::string refJoin(JoinHostModel& model, bool flycast, const std::string& name, const std::string& core, bool right, bool different,
	    EsVersusPrints theirs, EsVersusJoinResult& kind)
	{
		kind = EsVersusJoinResult::Ok;
		if (!right && (flycast || !different))
		{
			model.adviceCalls++;
			kind = EsVersusJoinResult::Error;
			return name + "\n" + model.advice;
		}
		if (!model.readOk)
		{
			model.readCalls++;
			kind = EsVersusJoinResult::Error;
			return refNotInstalled(flycast, core);
		}
		model.readCalls++;
		if (model.prints.core != theirs.core)
		{
			kind = EsVersusJoinResult::Error;
			return flycast ? mark("You do not have the same version of Flycast as the other player. Update it on both computers.")
			               : mark("You do not have the same version of the core as your friend. Update it on both computers:") + " " + core;
		}
		if (model.prints.game != theirs.game && !flycast)
		{
			kind = EsVersusJoinResult::Question;
			if (!right)
				model.adviceCalls++;
			return (right ? mark("Your friend's file of this game is not the same as yours, which is right.") : model.advice) + "\n" +
			    mark("The match may stop working. Join anyway?");
		}
		return "";
	}

	bool refRefusal(JoinHostModel& model, bool flycast, const std::string& name, const std::string& core, bool right, bool different,
	    EsVersusPrints& prints)
	{
		if (!right && (flycast || !different))
		{
			model.adviceCalls++;
			return true;
		}
		if (!model.readOk)
		{
			model.readCalls++;
			return true;
		}
		model.readCalls++;
		prints = model.prints;
		return false;
	}

	void testJoinAndRefusal()
	{
		for (int round = 0; round < 2000; ++round)
		{
			const bool flycast = yes();
			const bool right = yes();
			const bool different = yes();
			const bool readOk = yes();
			const std::string name = randomText(12);
			const std::string core = randomText(12);
			const std::string advice = randomText(12);
			const EsVersusPrints prints{ static_cast<uint16_t>(below(4)), static_cast<uint16_t>(below(4)) };
			const EsVersusPrints theirs{ static_cast<uint16_t>(below(4)), static_cast<uint16_t>(below(4)) };

			JoinHostModel ffiModel{ advice, readOk, prints };
			JoinHostModel refModel{ advice, readOk, prints };
			EsVersusJoinHost host{ &ffiModel, joinAdvice, joinReadPrints };
			std::vector<Piece> pieces;
			const EsVersusJoinResult kind = es_versus_join_check(flycast, view(name), view(core), right, different, &host, theirs, &pieces, collectPiece);
			EsVersusJoinResult expectedKind;
			const std::string expected = refJoin(refModel, flycast, name, core, right, different, theirs, expectedKind);
			check(kind == expectedKind, "join kind");
			check(canonical(pieces) == expected, "join message");
			check(ffiModel.adviceCalls == refModel.adviceCalls && ffiModel.readCalls == refModel.readCalls, "join callback calls");

			JoinHostModel ffiRefusal{ advice, readOk, prints };
			JoinHostModel refRefusalModel{ advice, readOk, prints };
			EsVersusJoinHost refusalHost{ &ffiRefusal, joinAdvice, joinReadPrints };
			EsVersusPrints ffiPrints{ 0xAAAA, 0xBBBB };
			pieces.clear();
			const bool refused = es_versus_refusal(flycast, view(name), view(core), right, different, &refusalHost, &ffiPrints, &pieces, collectPiece);
			EsVersusPrints expectedPrints{ 0xAAAA, 0xBBBB };
			const bool expectedRefused = refRefusal(refRefusalModel, flycast, name, core, right, different, expectedPrints);
			std::string expectedRefusalMessage;
			if (expectedRefused)
			{
				if (!right && (flycast || !different))
					expectedRefusalMessage = name + "\n" + advice;
				else
					expectedRefusalMessage = refNotInstalled(flycast, core);
			}
			check(refused == expectedRefused, "refusal flag");
			check(canonical(pieces) == expectedRefusalMessage, "refusal message");
			check(ffiPrints.game == expectedPrints.game && ffiPrints.core == expectedPrints.core, "refusal prints");
			check(ffiRefusal.adviceCalls == refRefusalModel.adviceCalls && ffiRefusal.readCalls == refRefusalModel.readCalls, "refusal callback calls");
		}
		check(es_versus_refusal(false, view(std::string()), view(std::string()), true, false, nullptr, nullptr, nullptr, nullptr), "refusal null host");
	}

	void testVersusListsAndTitle()
	{
		for (int i = 0; i < 2000; ++i)
		{
			const std::string path = randomText(20) + (yes() ? "(" + randomText(4) + ").zip" : yes() ? "[" + randomText(4) + "].zip"
			                                                                                         : "");
			std::string found;
			es_versus_cartridge_title(view(path), &found, append);
			const std::string stem = oldStem(path);
			const size_t cut = stem.find_first_of("([");
			const std::string expected = oldLower(oldTrim(stem.substr(0, cut)));
			check(found == expected, "cartridge title");
		}
		for (int round = 0; round < 150; ++round)
		{
			const int count = below(8);
			VersusList list;
			std::vector<std::string> ids, names;
			for (int i = 0; i < count; ++i)
			{
				ids.push_back("vs" + std::to_string(i) + (yes() ? "_" : "-") + std::to_string(below(20)));
				names.push_back(std::to_string(i) + ":" + randomText(8));
				EsVersus* versus = parseVersus(versusJson(ids.back(), names.back(), "arcade", "fbneo", { "g" + std::to_string(i) }, false));
				check(versus != nullptr, "parse versus list");
				if (versus != nullptr)
					list.items.push_back(versus);
			}
			const std::string query = count > 0 && yes() ? ids[static_cast<size_t>(below(count))] : randomText(8);
			std::vector<const EsVersus*> views;
			for (EsVersus* versus : list.items)
				views.push_back(versus);
			const int64_t found = es_versus_find_by_id(view(query), views.data(), views.size());
			int64_t expected = -1;
			for (int i = 0; i < count; ++i)
				if (ids[static_cast<size_t>(i)] == query)
				{
					expected = i;
					break;
				}
			check(found == expected, "find by id");

			std::vector<size_t> order(list.items.size());
			check(es_versus_sort_by_name(views.data(), views.size(), order.data()), "sort by name ok");
			std::vector<size_t> expectedOrder;
			for (int i = 0; i < count; ++i)
				expectedOrder.push_back(static_cast<size_t>(i));
			std::sort(expectedOrder.begin(), expectedOrder.end(), [&](size_t a, size_t b)
			    { return names[a] < names[b]; });
			check(order == expectedOrder, "sort by name");
		}
		check(es_versus_find_by_id(view(std::string()), nullptr, 0) == -1, "find by id empty");
		check(es_versus_find_by_id(view(std::string()), nullptr, 1) == -1, "find by id null");
		check(es_versus_sort_by_name(nullptr, 0, nullptr), "sort empty");
		check(!es_versus_sort_by_name(nullptr, 1, nullptr), "sort null");

		for (int i = 0; i < 1000; ++i)
		{
			std::vector<std::string> files;
			for (int count = below(10); count > 0; --count)
			{
				std::string file = randomText(14);
				if (below(3) != 0)
					file += yes() ? ".json" : (yes() ? ".JSON" : ".txt");
				files.push_back(file);
			}
			std::vector<EsText> views;
			for (const std::string& file : files)
				views.push_back(view(file));
			std::vector<std::string> found;
			es_versus_definition_files(views.data(), views.size(), &found, addItem);
			std::vector<std::string> expected;
			for (const std::string& file : files)
				if (oldLower(oldExtension(file)) == ".json")
					expected.push_back(file);
			check(found == expected, "versus definition files");
		}
	}

	struct GameSystemModel
	{
		bool game = true;
		bool collection = false;
		bool root = true;
		std::vector<uint32_t> platforms;
		std::vector<FileModel> files;
	};

	struct GameHostContext
	{
		std::vector<GameSystemModel>* systems = nullptr;
		std::vector<FileModel*> files;
		std::vector<FileModel*> rightCalls;
	};

	size_t gameSystemCount(void* out)
	{
		return static_cast<GameHostContext*>(out)->systems->size();
	}

	void* gameSystemAt(void* out, size_t index)
	{
		auto& systems = *static_cast<GameHostContext*>(out)->systems;
		return index < systems.size() ? &systems[index] : nullptr;
	}

	bool gameIsGameSystem(void*, void* system)
	{
		return static_cast<GameSystemModel*>(system)->game;
	}

	bool gameIsCollection(void*, void* system)
	{
		return static_cast<GameSystemModel*>(system)->collection;
	}

	bool gameHasRoot(void*, void* system)
	{
		return static_cast<GameSystemModel*>(system)->root;
	}

	bool gameHasPlatformId(void*, void* system, uint32_t platform)
	{
		const auto& platforms = static_cast<GameSystemModel*>(system)->platforms;
		return std::find(platforms.begin(), platforms.end(), platform) != platforms.end();
	}

	bool gameListFiles(void* out, void* system)
	{
		auto* context = static_cast<GameHostContext*>(out);
		auto* model = static_cast<GameSystemModel*>(system);
		if (!model->root)
			return false;
		context->files.clear();
		for (FileModel& file : model->files)
			context->files.push_back(&file);
		return true;
	}

	size_t gameFileCount(void* out)
	{
		return static_cast<GameHostContext*>(out)->files.size();
	}

	void* gameFileAt(void* out, size_t index)
	{
		const auto& files = static_cast<GameHostContext*>(out)->files;
		return index < files.size() ? files[index] : nullptr;
	}

	bool gameFileRemote(void*, void* file)
	{
		return static_cast<FileModel*>(file)->remote;
	}

	void gameFilePath(void*, void* file, void* out, EsAppend add)
	{
		const std::string& path = static_cast<FileModel*>(file)->path;
		add(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
	}

	bool gameFileRight(void* out, const EsVersus*, void* file)
	{
		auto* context = static_cast<GameHostContext*>(out);
		auto* model = static_cast<FileModel*>(file);
		context->rightCalls.push_back(model);
		return model->right;
	}

	uint32_t platformId(const std::string& name)
	{
		const std::string cut = name.substr(0, name.find('\0'));
		return es_platform_from_name(view(cut));
	}

	bool oldIsOf(const GameSystemModel& system, const std::string& console)
	{
		if (!system.game || system.collection || !system.root)
			return false;
		const auto has = [&](const std::string& name)
		{
			const uint32_t id = platformId(name);
			return std::find(system.platforms.begin(), system.platforms.end(), id) != system.platforms.end();
		};
		return has(console) || (console == "megadrive" && has("genesis"));
	}

	bool oldIsArcade(const GameSystemModel& system)
	{
		if (!system.game || system.collection || !system.root)
			return false;
		const auto has = [&](const char* name)
		{
			const uint32_t id = platformId(name);
			return std::find(system.platforms.begin(), system.platforms.end(), id) != system.platforms.end();
		};
		return has("arcade") || has("neogeo") || has("naomi");
	}

	std::string refTitle(const std::string& path)
	{
		const std::string stem = oldStem(path);
		const size_t cut = stem.find_first_of("([");
		return oldLower(oldTrim(stem.substr(0, cut)));
	}

	void* oldFindCartridge(const VersusModel& versus, std::vector<GameSystemModel>& systems, std::vector<FileModel*>& rightCalls)
	{
		std::vector<std::string> names;
		for (const std::string& game : versus.games)
			names.push_back(oldLower(game));
		FileModel* near = nullptr;
		for (GameSystemModel& system : systems)
		{
			if (!oldIsOf(system, versus.system))
				continue;
			for (FileModel& file : system.files)
			{
				if (file.remote)
					continue;
				rightCalls.push_back(&file);
				if (file.right)
					return &file;
				if (near == nullptr && std::find(names.begin(), names.end(), refTitle(file.path)) != names.end())
					near = &file;
			}
		}
		return near;
	}

	void* oldFindArcade(const VersusModel& versus, std::vector<GameSystemModel>& systems)
	{
		for (GameSystemModel& system : systems)
		{
			if (!oldIsArcade(system))
				continue;
			for (FileModel& file : system.files)
				if (!file.remote && std::find(versus.games.begin(), versus.games.end(), oldStem(file.path)) != versus.games.end())
					return &file;
		}
		return nullptr;
	}

	void* oldFindGame(const VersusModel& versus, std::vector<GameSystemModel>& systems, std::vector<FileModel*>& rightCalls)
	{
		return versus.cartridge ? oldFindCartridge(versus, systems, rightCalls) : oldFindArcade(versus, systems);
	}

	std::vector<uint32_t> randomPlatforms()
	{
		static const std::vector<std::string> names = { "megadrive", "genesis", "arcade", "neogeo", "naomi", "snes", "gb", "nes" };
		std::vector<uint32_t> platforms;
		for (const std::string& name : names)
			if (yes())
				platforms.push_back(platformId(name));
		return platforms;
	}

	std::string randomFileStem(const std::vector<std::string>& games)
	{
		static const std::vector<std::string> suffixes = { "", " (USA)", " [!]", " (Europe) (Rev 1)", "[a]" };
		if (!games.empty() && below(4) != 0)
		{
			std::string stem = games[static_cast<size_t>(below(static_cast<int>(games.size())))];
			const std::string suffix = suffixes[static_cast<size_t>(below(static_cast<int>(suffixes.size())))];
			const size_t cut = suffix.find_first_of("([");
			if (cut != std::string::npos && below(2) != 0)
				stem += suffix.substr(0, cut);
			else
				stem += suffix;
			if (below(3) == 0)
				stem = oldUpper(stem);
			return stem;
		}
		return "other" + std::to_string(below(4)) + std::string(1, static_cast<char>(below(2) ? 'A' : 'a'));
	}

	void testVersusGames()
	{
		const std::vector<std::string> consoles = { "megadrive", "genesis", "arcade", "snes", "gb", "MEGADRIVE" };
		const std::vector<std::string> gameNames = { "Game", "Street Fighter", "a\x00b", "test \x80" };
		for (int round = 0; round < 400; ++round)
		{
			const int versusCount = 1 + below(3);
			std::vector<VersusModel> models;
			VersusList list;
			for (int i = 0; i < versusCount; ++i)
			{
				std::vector<std::string> games;
				for (int g = 1 + below(3); g > 0; --g)
					games.push_back(gameNames[static_cast<size_t>(below(static_cast<int>(gameNames.size())))]);
				const std::string system = consoles[static_cast<size_t>(below(static_cast<int>(consoles.size())))];
				const bool cartridge = yes();
				EsVersus* versus = parseVersus(versusJson("v" + std::to_string(i), "V" + std::to_string(i), system, "fbneo", games, cartridge));
				check(versus != nullptr, "parse versus for games");
				if (versus == nullptr)
					continue;
				list.items.push_back(versus);
				models.push_back({ system, games, cartridge });
			}
			if (static_cast<int>(list.items.size()) != versusCount)
				continue;

			std::vector<GameSystemModel> systems;
			const int systemCount = below(5);
			for (int i = 0; i < systemCount; ++i)
			{
				GameSystemModel system;
				system.game = below(4) != 0;
				system.collection = below(5) == 0;
				system.root = below(5) != 0;
				system.platforms = randomPlatforms();
				const int fileCount = below(5);
				for (int f = 0; f < fileCount; ++f)
				{
					FileModel file;
					file.path = "/roms/" + randomFileStem(gameNames) + (yes() ? ".zip" : ".bin");
					file.remote = below(4) == 0;
					file.right = below(4) == 0;
					system.files.push_back(file);
				}
				systems.push_back(std::move(system));
			}

			GameHostContext context;
			context.systems = &systems;
			EsVersusGamesHost host{};
			host.context = &context;
			host.systemCount = gameSystemCount;
			host.systemAt = gameSystemAt;
			host.isGameSystem = gameIsGameSystem;
			host.isCollection = gameIsCollection;
			host.hasRoot = gameHasRoot;
			host.hasPlatformId = gameHasPlatformId;
			host.listFiles = gameListFiles;
			host.fileCount = gameFileCount;
			host.fileAt = gameFileAt;
			host.isRemote = gameFileRemote;
			host.filePath = gameFilePath;
			host.fileIsRight = gameFileRight;

			for (const VersusModel& model : models)
			{
				EsVersus* versus = list.items[static_cast<size_t>(&model - models.data())];
				for (int which = 0; which < 3; ++which)
				{
					context.rightCalls.clear();
					std::vector<FileModel*> expectedCalls;
					void* found = nullptr;
					void* expected = nullptr;
					if (which == 0)
					{
						found = es_versus_find_arcade(versus, &host);
						expected = oldFindArcade(model, systems);
					}
					else if (which == 1)
					{
						found = es_versus_find_cartridge(versus, &host);
						expected = oldFindCartridge(model, systems, expectedCalls);
					}
					else
					{
						found = es_versus_find_game(versus, &host);
						expected = oldFindGame(model, systems, expectedCalls);
					}
					check(found == expected, "versus find game");
					check(context.rightCalls == expectedCalls, "versus find right calls");
				}
			}

			// A match of a friend: the first definition with a name or a cartridge of the room
			std::string content;
			const uint8_t crcBytes[4] = { 0xCB, 0xF4, 0x39, 0x26 };
			content.append(reinterpret_cast<const char*>(crcBytes), 4);
			const uint64_t size = 9;
			for (int shift = 56; shift >= 0; shift -= 8)
				content += static_cast<char>((size >> shift) & 0xFF);
			const std::string digest = MD5(content).hexdigest();
			const uint16_t cartridgePrint = static_cast<uint16_t>(std::stoul(digest.substr(0, 4), nullptr, 16));

			const std::string roomGame = yes() && !gameNames.empty() ? gameNames[static_cast<size_t>(below(static_cast<int>(gameNames.size())))] : randomText(8);
			EsVersusPrints roomPrints{};
			roomPrints.game = yes() ? cartridgePrint : static_cast<uint16_t>(below(4));
			roomPrints.core = 0;

			std::vector<const EsVersus*> views;
			for (EsVersus* versus : list.items)
				views.push_back(versus);
			context.rightCalls.clear();
			std::vector<FileModel*> expectedCalls;
			void* foundGame = nullptr;
			const int64_t foundIndex = es_versus_find_in_list(view(roomGame), roomPrints, views.data(), views.size(), &host, &foundGame);
			int64_t expectedIndex = -1;
			void* expectedGame = nullptr;
			for (size_t i = 0; i < models.size(); ++i)
			{
				const bool byName = std::find(models[i].games.begin(), models[i].games.end(), roomGame) != models[i].games.end();
				const bool byCartridge = es_versus_has_print(list.items[i], roomPrints.game);
				if (!byName && !byCartridge)
					continue;
				expectedIndex = static_cast<int64_t>(i);
				expectedGame = oldFindGame(models[i], systems, expectedCalls);
				break;
			}
			check(foundIndex == expectedIndex, "find in list index");
			check(foundGame == expectedGame, "find in list game");
			check(context.rightCalls == expectedCalls, "find in list right calls");
		}
		check(es_versus_find_arcade(nullptr, nullptr) == nullptr, "find arcade null");
		check(es_versus_find_cartridge(nullptr, nullptr) == nullptr, "find cartridge null");
		check(es_versus_find_game(nullptr, nullptr) == nullptr, "find game null");
		void* game = reinterpret_cast<void*>(1);
		check(es_versus_find_in_list(view(std::string()), { 0, 0 }, nullptr, 0, nullptr, &game) == -1 && game == nullptr, "find in list empty");
	}
}   // namespace

int main()
{
	testNormalizeAndCache();
	testJsonFilesAndSendBody();
	testChallengeOrder();
	testChallengeGamesAndVersion();
	testServerAndMessages();
	testJoinAndRefusal();
	testVersusListsAndTitle();
	testVersusGames();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
