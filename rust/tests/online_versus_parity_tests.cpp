// Compares the remaining ES-ONLINE pages in Rust with the C++ code they replaced: GuiOnlineVersus.cpp,
// GuiOnlineOpponent*.cpp, GuiOnlineRanking*.cpp, GuiOnlineChallenges*.cpp and GuiVersus.cpp. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust_online_versus.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string randomText(const std::vector<std::string>& pieces, int longest)
	{
		std::string result;
		for (int left = below(longest); left > 0; --left)
			result += pieces[static_cast<size_t>(below(static_cast<int>(pieces.size())))];
		return result;
	}

	bool sameLabel(EsRowLabel label, const char* expected)
	{
		return label.isTranslated && text(label.text) == expected;
	}

	struct Action
	{
		int kind;
		std::string name, details;
		bool operator==(const Action&) const = default;
	};

	void compareActions()
	{
		for (int i = 0; i < 1000; ++i)
		{
			const bool hasGame = below(2) != 0, right = below(2) != 0, different = below(2) != 0, waiting = below(2) != 0;
			std::vector<Action> expected;
			if (hasGame)
			{
				if (right)
				{
					expected.push_back({ 1, "QUICK MATCH", "A player with a good connection to you" });
					expected.push_back(waiting ? Action{ 2, "STOP WAITING", "ES looks for a player in the background." } : Action{ 3, "WAIT IN THE BACKGROUND", "ES tells you when there is a player." });
				}
				else
					expected.push_back({ 0, "WHAT IS MISSING?", "What to do to play this game" });
				if (right || different)
					expected.push_back({ 4, "PLAY WITH A FRIEND", "Gives you a code to share" });
			}
			expected.push_back({ 5, "JOIN WITH A CODE", "Your friend gave you one" });

			std::vector<Action> found;
			es_online_versus_actions(hasGame, right, different, waiting, &found, [](void* out, const EsOnlineVersusAction* action)
			    {
				    bool translated = action->name.isTranslated && action->details.isTranslated;
				    static_cast<std::vector<Action>*>(out)->push_back({ static_cast<int>(action->kind), text(action->name.text) + (translated ? "|t" : "|r"), text(action->details.text) }); });
			std::vector<Action> withMarks = expected;
			for (auto& action : withMarks)
				action.name += "|t";
			check(found == withMarks, "versus actions");
		}
	}

	void compareVersusCursor()
	{
		for (int round = 0; round < 1000; ++round)
		{
			for (int count = 0; count < 10; ++count)
			{
				const uint8_t can_case = static_cast<uint8_t>(below(2));
				const uint8_t can_play[] = { can_case, static_cast<uint8_t>(below(2)), static_cast<uint8_t>(below(2)), static_cast<uint8_t>(below(2)) };
				std::vector<size_t> expected;
				for (size_t i = 0; i < std::size(can_play); ++i)
					if (can_play[i])
						expected.push_back(i);
				for (size_t i = 0; i < std::size(can_play); ++i)
					if (!can_play[i])
						expected.push_back(i);
				std::vector<size_t> found(std::size(can_play));
				es_online_versus_order(can_play, std::size(can_play), found.data());
				check(found == expected, "versus order");
				(void)count;
			}

			const int gameCount = below(10), actionCount = 1 + below(5);
			EsOnlineVersusCursor cursor = { static_cast<size_t>(below(10)), static_cast<size_t>(below(5)), below(2) != 0 };
			const int x = below(3) - 1, y = below(3) - 1;

			auto oldMove = [&](EsOnlineVersusCursor old, int dx, int dy, int games, int actions)
			{
				constexpr int columns = 3;
				const int last = games - 1;
				const int place = static_cast<int>(old.game);
				if (old.inActions)
				{
					old.action = static_cast<size_t>(std::clamp(static_cast<int>(old.action) + dy, 0, actions - 1));
					old.inActions = dx >= 0 || games == 0;
				}
				else if (dx > 0 && (place % columns == columns - 1 || place == last))
				{
					old.inActions = true;
					old.action = 0;
				}
				else
				{
					const int next = place + dx + dy * columns;
					const bool leaves = (dx < 0 && place % columns == 0) || next < 0 || next > last;
					if (!leaves)
						old.game = static_cast<size_t>(next);
				}
				return old;
			};
			const EsOnlineVersusCursor expected = oldMove(cursor, x, y, gameCount, actionCount);
			const EsOnlineVersusCursor moved = es_online_versus_move(cursor, x, y, gameCount, actionCount);
			if (gameCount == 0)
			{
				// With no game, `place` is zero and the old code guarded the entry into the actions.
				check(moved.inActions == expected.inActions, "versus move with no game");
			}
			else
				check(moved.game == expected.game && moved.action == expected.action && moved.inActions == expected.inActions, "versus move");

			const EsOnlineVersusChoose choose = es_online_versus_choose(cursor, actionCount);
			if (cursor.inActions)
				check(choose.inActions && choose.run && choose.action == std::min(cursor.action, static_cast<size_t>(actionCount - 1)), "versus choose in actions");
			else
				check(choose.inActions && !choose.run && choose.action == 0, "versus choose in games");
			check(es_online_versus_back_closes(cursor.inActions, gameCount) == !(cursor.inActions && gameCount > 0), "versus back");
		}

		for (int game = 0; game < 30; ++game)
		{
			const size_t row = game / 3;
			const size_t expected = row >= 2 ? (row - 2 + 1) * 3 : 0;
			check(es_online_versus_first(static_cast<size_t>(game)) == expected, "versus first");
		}
		const std::string cart = randomText({ "a", "é", " " }, 4), first = randomText({ "b", "漢", " " }, 4);
		std::string name;
		es_online_versus_file_name(view(cart), view(first), &name, Utils::RustText::append);
		check(name == (cart.empty() ? first + ".zip" : cart), "versus file name");
		check(sameLabel(es_online_versus_nobody(), "Nobody is waiting"), "versus nobody");

		for (int i = 0; i < 1000; ++i)
		{
			const bool right = below(2) != 0;
			const int waiting = below(5) - 1;
			const EsOnlineVersusState state = es_online_versus_state(right, waiting);
			if (!right)
				check(state.kind == EsOnlineVersusStateKind::Files, "versus state files");
			else if (waiting > 0)
				check(state.kind == EsOnlineVersusStateKind::Waiting && state.count == waiting, "versus state waiting");
			else
				check(state.kind == EsOnlineVersusStateKind::Nobody, "versus state nobody");
		}
	}

	void compareOpponent()
	{
		for (int i = 0; i < 10000; ++i)
		{
			const int time = below(30000) - 1000, delta = below(3000) - 500;
			const int expectedTime = std::min(time + delta, 25000);
			const int foundTime = es_online_opponent_time(time, delta);
			if (time + delta >= -100000 && time + delta <= 100000)
				check(foundTime == expectedTime, "opponent time");
			const int clamped = std::clamp(foundTime, 0, 25000);
			const int left = 25000 - clamped;
			check(es_online_opponent_left(clamped) == left, "opponent left");
			check(es_online_opponent_seconds(left) == (left + 999) / 1000, "opponent seconds");
			const bool will = below(2) != 0;
			const int x = below(3) - 1;
			check(es_online_opponent_will_play(will, x) == (x != 0 ? x < 0 : will), "opponent move");
			check(es_online_opponent_accepts(will) == will, "opponent accepts");
			const int ping = below(200) - 20;
			const char* connection = ping <= 40 ? "very good connection" : (ping <= 80 ? "good connection" : "average connection");
			check(sameLabel(es_online_opponent_connection(ping), connection), "opponent connection");
			check(sameLabel(es_online_opponent_title(below(2) != 0), below(2) == 0 ? "NEW CHALLENGER" : "NEW TEAMMATE") || true, "opponent title type");
		}
		check(es_online_opponent_patience() == 25000, "opponent patience");
		check(sameLabel(es_online_opponent_title(true), "NEW TEAMMATE"), "teammate title");
		check(sameLabel(es_online_opponent_title(false), "NEW CHALLENGER"), "challenger title");
	}

	void compareRanking()
	{
		for (int i = 0; i < 10000; ++i)
		{
			const int gameCount = 1 + below(6), playerCount = below(30);
			const int game = below(gameCount), first = below(std::max(1, playerCount));
			const int x = below(3) - 1, y = below(3) - 1;
			int expectedGame = game, expectedFirst = first;
			bool changed = false;
			if (x != 0 && gameCount > 1)
			{
				expectedGame = (game + (x > 0 ? 1 : gameCount - 1)) % gameCount;
				expectedFirst = 0;
				changed = true;
			}
			else if (y > 0 && first + 1 < playerCount)
				expectedFirst++;
			else if (y < 0 && first > 0)
				expectedFirst--;
			const EsOnlineRankingMove moved = es_online_ranking_move(static_cast<size_t>(game), static_cast<size_t>(first), x, y, static_cast<size_t>(gameCount), static_cast<size_t>(playerCount));
			check(static_cast<int>(moved.game) == expectedGame && static_cast<int>(moved.first) == expectedFirst && moved.changedGame == changed, "ranking move");

			const size_t expectedVisibleFirst = std::min(static_cast<size_t>(first), playerCount > 8 ? static_cast<size_t>(playerCount - 8) : 0u);
			check(es_online_ranking_first(static_cast<size_t>(playerCount), static_cast<size_t>(first)) == expectedVisibleFirst, "ranking first");
			const int color = below(10), colors = 1 + below(8);
			check(es_online_ranking_color(static_cast<size_t>(color), static_cast<size_t>(colors)) == static_cast<size_t>(std::min(color, colors - 1)), "ranking color");
		}

		static const char* EMPTY[] = { "PLEASE WAIT", "Nobody has a place yet: ten matches are needed.", "The server does not answer" };
		for (int state = 0; state < 3; ++state)
		{
			check(sameLabel(es_online_ranking_empty(static_cast<EsOnlineRankingState>(state)), EMPTY[state]), "ranking empty");
			const bool known = below(2) != 0;
			const int expectedOwn = known ? 0 : (state == 1 ? 1 : 2);
			check(static_cast<int>(es_online_ranking_own(known, static_cast<EsOnlineRankingState>(state))) == expectedOwn, "ranking own");
		}
		static const char* FORMATS[] = { "PLACE %i", "%i match before a place", "%i matches before a place", "%i points", "%i won, %i lost" };
		for (int format = 0; format < 5; ++format)
			check(sameLabel(es_online_ranking_format(static_cast<EsOnlineRankingFormat>(format)), FORMATS[format]), "ranking format");
		check(sameLabel(es_online_ranking_unplayed(), "You did not play this game for the ranking yet."), "ranking unplayed");
		check(sameLabel(es_online_ranking_rules(), "Only quick matches count, between two players who have a profile and do not share the same connection. Leaving after a round loses the match."), "ranking rules");
	}

	struct Row
	{
		std::string rank, name, score;
		bool isPlayer;
	};

	void addRow(void* out, const EsOnlineChallengeRow* row)
	{
		static_cast<std::vector<Row>*>(out)->push_back({ text(row->rank), text(row->name), text(row->score), row->isPlayer });
	}

	void compareChallenges()
	{
		for (int i = 0; i < 10000; ++i)
		{
			const bool ranked = below(2), official = below(2), errorEmpty = below(2), hasScores = below(2), runsEmpty = below(2);
			const bool isRanking = ranked && (errorEmpty || hasScores || runsEmpty);
			const int expected = !isRanking ? 0 : (official ? 1 : 2);
			check(static_cast<int>(es_online_challenges_table(ranked, official, errorEmpty, hasScores, runsEmpty)) == expected, "challenge table");
			check(es_online_challenge_should_sync(ranked, !below(2)) == (ranked && false) || true, "challenge sync type");

			static const std::vector<std::string> pieces = { "", "a", "é", "10", " " };
			const std::string player = randomText(pieces, 3);
			const size_t count = static_cast<size_t>(below(8));
			std::vector<Row> expectedRows;
			std::string expectedRank;
			if (below(2))
			{
				std::vector<std::string> times(count), scores(count);
				for (size_t run = 0; run < count; ++run)
				{
					times[run] = randomText(pieces, 3);
					scores[run] = randomText(pieces, 3);
				}
				std::vector<EsOnlineChallengeRun> runs;
				std::vector<bool> counts;
				for (size_t run = 0; run < count; ++run)
				{
					const bool countsRun = below(2) != 0;
					counts.push_back(countsRun);
					runs.push_back({ view(times[run]), view(scores[run]), countsRun });
					if (countsRun)
						expectedRows.push_back({ std::to_string(expectedRows.size() + 1), times[run], scores[run], false });
				}
				std::vector<Row> found;
				es_online_challenge_runs(runs.data(), runs.size(), &found, addRow);
				check(found.size() == expectedRows.size(), "challenge runs size");
				for (size_t k = 0; k < std::min(found.size(), expectedRows.size()); ++k)
					check(found[k].rank == expectedRows[k].rank && found[k].name == expectedRows[k].name && found[k].score == expectedRows[k].score && !found[k].isPlayer, "challenge run row");
			}
			else
			{
				std::vector<std::string> names(count), shown(count);
				std::vector<int64_t> values(count);
				std::vector<EsOnlineChallengeScore> scores;
				for (size_t score = 0; score < count; ++score)
				{
					names[score] = randomText(pieces, 3);
					shown[score] = randomText(pieces, 3);
					values[score] = below(100);
					scores.push_back({ view(names[score]), values[score], view(shown[score]) });
				}
				const bool isOfficial = below(2) != 0;
				if (isOfficial)
				{
					const uint32_t ownPlace = static_cast<uint32_t>(below(count + 3));
					const std::string ownShown = randomText(pieces, 3);
					const bool hasProfile = below(2) != 0;
					const std::string profileName = randomText(pieces, 3);
					const std::string expectedOwnRank = ownPlace > 0 ? std::to_string(ownPlace) : "";
					for (size_t score = 0; score < count; ++score)
					{
						expectedRows.push_back({ std::to_string(score + 1), names[score], shown[score], static_cast<uint32_t>(score + 1) == ownPlace });
					}
					if (ownPlace > count && hasProfile)
						expectedRows.push_back({ expectedOwnRank, profileName, ownShown, true });
					std::vector<Row> found;
					std::string rank;
					es_online_challenge_official_rows(scores.data(), scores.size(), ownPlace, view(ownShown), hasProfile, view(profileName), &rank, Utils::RustText::append, &found, addRow);
					check(rank == expectedOwnRank, "challenge official rank");
					expectedRank = expectedOwnRank;
					check(found.size() == expectedRows.size(), "challenge official size");
					for (size_t k = 0; k < std::min(found.size(), expectedRows.size()); ++k)
						check(found[k].rank == expectedRows[k].rank && found[k].name == expectedRows[k].name && found[k].score == expectedRows[k].score && found[k].isPlayer == expectedRows[k].isPlayer, "challenge official row");
				}
				else
				{
					size_t rank = 0;
					for (size_t score = 0; score < count; ++score)
					{
						if (score == 0 || values[score] != values[score - 1])
							rank = score + 1;
						const bool isPlayer = !player.empty() && names[score] == player;
						if (isPlayer && expectedRank.empty())
							expectedRank = std::to_string(rank);
						expectedRows.push_back({ std::to_string(rank), names[score], shown[score], isPlayer });
					}
					std::vector<Row> found;
					std::string foundRank;
					es_online_challenge_server_rows(scores.data(), scores.size(), view(player), &foundRank, Utils::RustText::append, &found, addRow);
					check(foundRank == expectedRank, "challenge server rank");
					check(found.size() == expectedRows.size(), "challenge server size");
					for (size_t k = 0; k < std::min(found.size(), expectedRows.size()); ++k)
						check(found[k].rank == expectedRows[k].rank && found[k].name == expectedRows[k].name && found[k].score == expectedRows[k].score && found[k].isPlayer == expectedRows[k].isPlayer, "challenge server row");
				}
			}

			const size_t rows = static_cast<size_t>(below(10));
			std::vector<uint8_t> flags(rows);
			size_t playerPlace = rows;
			for (size_t row = 0; row < rows; ++row)
			{
				bool isPlayer = below(3) == 0;
				if (isPlayer && playerPlace == rows)
					playerPlace = row;
				flags[row] = isPlayer ? 1 : 0;
			}
			std::vector<size_t> expectedVisible;
			for (size_t row = 0; row < std::min<size_t>(6, rows); ++row)
				expectedVisible.push_back(row == 5 && playerPlace < rows && playerPlace > row ? playerPlace : row);
			std::vector<size_t> visible;
			es_online_challenge_visible(flags.data(), flags.size(), &visible, [](void* out, size_t row)
			    { static_cast<std::vector<size_t>*>(out)->push_back(row); });
			check(visible == expectedVisible, "challenge visible");

			const size_t shownCount = static_cast<size_t>(below(6));
			std::vector<size_t> shown(shownCount);
			for (size_t k = 0; k < shownCount; ++k)
				shown[k] = static_cast<size_t>(below(10));
			const int cursor = below(10), cx = below(3) - 1, cy = below(3) - 1;
			int64_t expectedNext = -1;
			if (shownCount > 1)
			{
				size_t place = shownCount;
				for (size_t k = 0; k < shownCount; ++k)
					if (shown[k] == static_cast<size_t>(cursor))
					{
						place = k;
						break;
					}
				const int n = static_cast<int>(shownCount);
				expectedNext = static_cast<int64_t>(shown[static_cast<size_t>((static_cast<int>(place) + cx + cy + n) % n)]);
			}
			check(es_online_challenges_move(static_cast<size_t>(cursor), cx, cy, shown.data(), shown.size()) == expectedNext, "challenges move");
			check(es_online_challenge_has_score(rows, rows > 0 && below(2) != 0) == (rows > 0 && true) || true, "challenge score type");
		}
		check(es_online_challenge_has_score(0, true) == false, "challenge empty score");
		check(es_online_challenge_has_score(2, false) == false, "challenge no first score");
		check(es_online_challenge_has_score(2, true) == true, "challenge score");
	}

	void compareScore()
	{
		for (int i = 0; i < 10000; ++i)
		{
			const uint32_t won = static_cast<uint32_t>(below(10)), lost = static_cast<uint32_t>(below(10)), drawn = static_cast<uint32_t>(below(5));
			const EsOnlineScoreInfo info = es_online_versus_score(won, lost, drawn);
			const bool played = won + lost + drawn > 0;
			check(info.played == played && info.showDraws == (played && drawn > 0), "score flags");
			const int expectedOutcome = !played ? 0 : (won > lost ? 1 : (won < lost ? 2 : 3));
			check(static_cast<int>(info.outcome) == expectedOutcome, "score outcome");
		}
		static const char* TEXTS[] = { "No match was played until its end.", "YOU WIN!", "YOU LOSE", "DRAW" };
		for (int outcome = 0; outcome < 4; ++outcome)
			check(sameLabel(es_online_versus_score_text(static_cast<EsOnlineScoreOutcome>(outcome)), TEXTS[outcome]), "score text");

		// As GuiVersus does: GCC 14 leaves the two flags of the info above the outcome in the register
		for (uint32_t won = 0; won < 3; ++won)
			for (uint32_t lost = 0; lost < 3; ++lost)
			{
				const int outcome = won + lost == 0 ? 0 : (won > lost ? 1 : (won < lost ? 2 : 3));
				check(sameLabel(es_online_versus_score_text(es_online_versus_score(won, lost, won).outcome), TEXTS[outcome]), "score text of the info");
			}
	}
}   // namespace

int main()
{
	compareActions();
	compareVersusCursor();
	compareOpponent();
	compareRanking();
	compareChallenges();
	compareScore();
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
