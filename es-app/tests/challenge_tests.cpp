// The C++ side of the challenges. The rules of the referee are tested in rust/es-utils/src/challenge_run.rs.

#include "challenges/Challenge.h"
#include "es_rust.h"
#include "online/OnlineFilter.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

namespace fs = std::filesystem;

static int failures = 0;

#define CHECK(condition)                                                                 \
	do                                                                                   \
	{                                                                                    \
		if (!(condition))                                                                \
		{                                                                                \
			std::cerr << __FILE__ << ":" << __LINE__ << ": " << #condition << std::endl; \
			failures++;                                                                  \
		}                                                                                \
	} while (false)

static const char* const DEFINITION = R"({"format":1,"id":"tap","name":"Tap é","genre":"action","system":"gb","core":"gambatte",
	"games":["Tap","Tap 2"],"md5":["ABCD"],"end":"2000-01-01","options":{"a":"b"},
	"score":{"address":"c0a0","length":2},"playing":{"address":"c0a5","value":1}})";

static std::vector<std::shared_ptr<const Challenge>> readList(std::vector<std::string>& errors)
{
	return Challenge::read("{\"challenges\":[" + std::string(DEFINITION) + ",{\"id\":\"wrong\"}]}", Challenge::Source::Server, errors);
}

static void testDefinitions()
{
	std::vector<std::string> errors;
	const auto list = readList(errors);
	CHECK(list.size() == 1 && errors.size() == 1);
	CHECK(errors[0].starts_with("wrong: "));

	const Challenge& challenge = *list.at(0);
	CHECK(challenge.id == "tap" && challenge.name == "Tap é" && challenge.core == "gambatte" && challenge.isRanked());
	CHECK((challenge.games() == std::vector<std::string>{ "Tap", "Tap 2" }));
	CHECK((challenge.hashes() == std::vector<std::string>{ "abcd" }));
	CHECK(challenge.coreOptions().at("a") == "b");
	int64_t days = 0;
	CHECK(challenge.state(days) == Challenge::State::Over && days == -1);

	errors.clear();
	CHECK(Challenge::read("", Challenge::Source::Player, errors).empty() && errors.size() == 1);
}

// Answers as RetroArch does: the score is 10 more at each reading
static void playGame(int game, const std::atomic<bool>& stop)
{
	int score = 0;
	while (!stop)
	{
		char question[256];
		sockaddr_in from{};
		socklen_t length = sizeof(from);
		const ssize_t size = recvfrom(game, question, sizeof(question), 0, reinterpret_cast<sockaddr*>(&from), &length);
		if (size <= 0)
			continue;

		std::string answer;
		if (std::string(question, size) == "READ_CORE_MEMORY c0a5 1")
			answer = "READ_CORE_MEMORY c0a5 01\n";
		else if (std::string(question, size) == "READ_CORE_MEMORY c0a0 2")
		{
			score += 10;
			char text[64];
			snprintf(text, sizeof(text), "READ_CORE_MEMORY c0a0 %02X %02X\n", score >> 8, score & 255);
			answer = text;
		}
		if (!answer.empty())
			sendto(game, answer.data(), answer.size(), 0, reinterpret_cast<const sockaddr*>(&from), length);
	}
}

static void testSession(const fs::path& folder)
{
	std::vector<std::string> errors;
	const auto challenge = readList(errors).at(0);
	const ChallengeHistory history((folder / "new folder" / "history.json").string());
	CHECK(history.runs("tap").empty());

	const int game = socket(AF_INET, SOCK_DGRAM, 0);
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	const timeval patience{ 0, 100000 };
	setsockopt(game, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
	CHECK(bind(game, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
	socklen_t length = sizeof(address);
	CHECK(getsockname(game, reinterpret_cast<sockaddr*>(&address), &length) == 0);

	std::atomic<bool> stop = false;
	std::thread player(playGame, game, std::cref(stop));
	ChallengeSession session(challenge, ntohs(address.sin_port), { 50, 20 }, { "Go", "Continued", "Rank" });
	CHECK(session.isRunning());
	std::this_thread::sleep_for(std::chrono::seconds(3));
	const EsChallengeSession result = session.finish(history);
	stop = true;
	player.join();
	close(game);

	CHECK(result.readable && result.saved && result.runs == 1 && result.valid == 1 && result.best > 50);
	CHECK(!session.isRunning());

	auto runs = history.runs("tap");
	CHECK(runs.size() == 1 && runs[0].score == result.best && runs[0].counts() && !runs[0].sent && !runs[0].key.empty());
	CHECK(history.markSent(runs[0].key));
	CHECK(history.runs("tap")[0].sent);
	CHECK(history.runs("other").empty());
}

static void testGameThatDoesNotStart(const fs::path& folder)
{
	std::vector<std::string> errors;
	const auto challenge = readList(errors).at(0);
	const uint16_t port = ChallengeSession::freePort();
	CHECK(port != 0);
	{
		ChallengeSession abandoned(challenge, port, {}, {});
	}
	ChallengeSession session(challenge, port, {}, {});
	const EsChallengeSession result = session.finish(ChallengeHistory((folder / "nothing.json").string()));
	CHECK(!result.readable && result.saved && result.runs == 0);
	CHECK(!fs::exists(folder / "nothing.json"));
}

static void testScores()
{
	std::vector<ChallengeScore> scores;
	CHECK(readChallengeScores(R"({"scores":[{"player":"A","score":5},{"player":"B","score":9,"finished":true}]})", scores));
	CHECK(scores.size() == 2 && scores[0].player == "B" && scores[0].score == 9 && scores[0].finished);
	CHECK(!readChallengeScores("<html>", scores) && scores.empty());
}

static void testTimes()
{
	std::vector<std::string> errors;
	const auto race = Challenge::read(R"({"format":1,"id":"race","system":"snes","core":"snes9x","games":["Race"],"goal":"time",
		"score":{"address":"c0","length":3,"format":"time"},"playing":{"address":"50","value":1},"finished":{"address":"d40","value":5}})",
	    Challenge::Source::Player, errors);
	CHECK(race.size() == 1 && race[0]->isTimed && race[0]->show(17834) == "2'58\"34" && race[0]->show(605) == "0'06\"05");

	std::vector<ChallengeScore> times;
	CHECK(readChallengeScores(R"({"scores":[{"player":"A","score":900},{"player":"B","score":500}]})", times, true) && times[0].player == "B");
}

static void testFilter()
{
	std::vector<std::string> errors;
	CHECK(readList(errors)[0]->genre == "action");

	OnlineFilter filter({ "race", "action", "", "race", "puzzle" });
	std::vector<std::string> genres;
	for (size_t index = 0; index < filter.genreCount(); ++index)
		genres.push_back(filter.genre(index));
	CHECK(filter.isUseful() && genres == std::vector<std::string>({ "", "race", "action" }));
	CHECK(filter.shown().size() == 5 && filter.next(-1) == 2 && filter.next(1) == 1);
	filter.choose(1);
	CHECK(filter.shown() == std::vector<size_t>({ 0, 3 }) && filter.shows(3) && !filter.shows(4));
	filter.choose(9);
	CHECK(filter.chosen() == 2 && filter.next(1) == 0 && filter.shown() == std::vector<size_t>({ 1 }));

	CHECK(!OnlineFilter({ "action", "action" }).isUseful());
	CHECK(!OnlineFilter({}).isUseful());
}

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-challenge-XXXXXX").string();
	const fs::path folder = mkdtemp(pattern.data());

	testDefinitions();
	testSession(folder);
	testGameThatDoesNotStart(folder);
	testScores();
	testTimes();
	testFilter();

	fs::remove_all(folder);
	if (failures == 0)
		std::cout << "challenge tests: OK" << std::endl;
	return failures == 0 ? 0 : 1;
}
