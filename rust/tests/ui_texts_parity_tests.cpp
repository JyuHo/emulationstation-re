// Compares the remaining text and plural rules in Rust with the C++ code they replaced:
// GuiChallengeText.cpp, GuiChallenge.cpp, GuiChallengeScores.cpp, GuiOnline.cpp, GuiOnlineVersusDraw.cpp,
// GuiOnlineOpponentQuestion.cpp, GuiOnlineChallengesScores.cpp, GuiVersus.cpp, GuiOnlineRankingDraw.cpp,
// GuiThemeInstaller.cpp, InstallerChoices.cpp, GuiGameOptionsCollections.cpp, GuiFavoriteMusicSelector.cpp,
// GuiKeyMappingEditorList.cpp, GuiControllersSettingsPlayers.cpp, GuiScraperAccounts.cpp,
// SystemViewCursorMove.cpp and DetailedContainerFolder.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_details.h"
#include "es_rust_small_lists.h"
#include "es_rust_ui_texts.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20270101);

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

	std::string word()
	{
		static const std::vector<std::string> words = { "", "a", "é", "漢", "100%", "a\0b", "\xff", " + ", "  " };
		return words[static_cast<size_t>(below(static_cast<int>(words.size())))];
	}

	struct Host
	{
		bool french = true;   // 0 and 1 are singular
		bool longItems = false;
		bool longFolder = false;
	};

	std::string translateMessage(const Host&, const std::string& message)
	{
		if (message == "Over")
			return "Terminé";
		if (message == "No end date")
			return "Sans fin";
		if (message == "Last day")
			return "Dernier jour";
		if (message == "The score could not be read: the core does not give the memory of this game.")
			return "Lecture impossible (100%%)";
		if (message == "Your score could not be saved: check the free space.")
			return "Sauvegarde impossible : %s";
		if (message == "Your time: %s")
			return "%s = temps (100%%)";
		if (message == "Your score: %s")
			return "Score : %s";
		if (message == "This game does not count: it was continued, or its settings were not the right ones.")
			return "Partie non comptée";
		if (message == "No time: only a finished race counts.")
			return "Aucun temps";
		if (message == "No score this time.")
			return "Aucun score";
		if (message == "Game finished")
			return "Partie finie";
		if (message == "Does not count: continued")
			return "Continue";
		if (message == "Does not count: wrong settings")
			return "Mauvais réglages";
		if (message == "Sent")
			return "Envoyé";
		if (message == "My best time")
			return "Mon meilleur temps";
		if (message == "My best score")
			return "Mon meilleur score";
		if (message == "My rank")
			return "Mon rang";
		if (message == "My games")
			return "Mes parties";
		if (message == "Matches won: %i")
			return "Gagnés : %i sur 100%%";
		if (message == "Matches lost: %i")
			return "Perdus : %i";
		if (message == "Draws: %i")
			return "Nuls : %i";
		if (message == "PLACE %i")
			return "PLACE %i (%% ok)";
		if (message == "%i match before a place")
			return "Encore %i match avant une place";
		if (message == "%i matches before a place")
			return "Encore %i matchs avant une place";
		if (message == "%i points")
			return "%i points (100%%)";
		if (message == "%i won, %i lost")
			return "%i gagnés, %i perdus";
		if (message == "No items")
			return "Aucun élément";
		if (message == "THEME UNINSTALLED SUCCESSFULLY")
			return "THÈME DÉSINSTALLÉ (%%)";
		if (message == "AN ERROR OCCURRED")
			return "ERREUR";
		if (message == "'%s' ADDED TO DOWNLOAD QUEUE")
			return "'%s' AJOUTÉ (100%%)";
		if (message == "ADD TO %s")
			return "AJOUTER À %s (100%%)";
		if (message == "REMOVE FROM %s")
			return "RETIRER DE %s";
		if (message == "P%i'S CONTROLLER")
			return "MANETTE %i (%% ok)";
		if (message == "NOT CONNECTED")
			return "NON CONNECTÉ (100%%)";
		if (message == "NOT CONFIGURED")
			return "NON CONFIGURÉ";
		if (message == "CONFIGURATION")
			return "CONFIGURATION";
		return "<" + message + ">";
	}

	void translateCallback(void* context, EsText source, bool isTranslated, void* out, EsAppend add) noexcept
	{
		const Host& host = *static_cast<const Host*>(context);
		const std::string words = text(source);
		const std::string result = isTranslated ? translateMessage(host, words) : words;
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	std::string tr(const Host& host, const std::string& message)
	{
		return translateMessage(host, message);
	}

	std::string labelText(const Host& host, EsRowLabel label)
	{
		const std::string words = text(label.text);
		return label.isTranslated ? tr(host, words) : words;
	}

	std::string pluralMessage(const Host& host, EsUiPlural plural, int32_t count)
	{
		const bool one = host.french ? count <= 1 : count == 1;
		switch (plural)
		{
		case EsUiPlural::StartsInDays:
			return one ? "Commence dans %i jour (%% un)" : "Commence dans %i jours (%% plusieurs)";
		case EsUiPlural::DaysLeft:
			return one ? "%i jour restant (%% un)" : "%i jours restants (%% plusieurs)";
		case EsUiPlural::PlayersWaiting:
			return one ? "%i joueur attend (%% un)" : "%i joueurs attendent (%% plusieurs)";
		case EsUiPlural::SecondsToAnswer:
			return one ? "%i seconde pour répondre (%% un)" : "%i secondes pour répondre (%% plusieurs)";
		case EsUiPlural::Accounts:
			return one ? "%i COMPTE SUR %i (%% un)" : "%i COMPTES SUR %i (%% plusieurs)";
		case EsUiPlural::Collections:
			return one ? "%i COLLECTION (%% une)" : "%i COLLECTIONS (%% plusieurs)";
		case EsUiPlural::Items:
			if (host.longItems)
				return "%i " + std::string(400, 'x');
			return one ? "%i ITEM (%% un)" : "%i ITEMS (%% plusieurs)";
		case EsUiPlural::Games:
			return one ? "%i GAME (%% un)" : "%i GAMES (%% plusieurs)";
		case EsUiPlural::FolderGames:
			if (host.longFolder)
				return "%i " + std::string(2100, 'y') + " %s";
			return one ? "Ce dossier a %i jeu, dont : %s" : "Ce dossier a %i jeux, dont : %s";
		}
		return "";
	}

	void pluralCallback(void* context, EsUiPlural plural, int32_t count, void* out, EsAppend add) noexcept
	{
		const Host& host = *static_cast<const Host*>(context);
		const std::string result = pluralMessage(host, plural, count);
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	std::string joystickText(const Host& host, const std::string& words)
	{
		if (words == "south")
			return "bas";
		if (words == "start")
			return "départ";
		if (words == "left trigger")
			return "gâchette gauche";
		if (words == "D-PAD UP")
			return "haut";
		return "j:" + words;
	}

	void joystickCallback(void* context, EsText source, void* out, EsAppend add) noexcept
	{
		const Host& host = *static_cast<const Host*>(context);
		const std::string result = joystickText(host, text(source));
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	EsUiTexts hostOf(Host& host)
	{
		return { &host, translateCallback, pluralCallback, joystickCallback };
	}

	std::string formatTemplate(const std::string& format, int value)
	{
		return Utils::String::format(format.c_str(), value);
	}

	std::string formatInts(const std::string& format, int first, int second)
	{
		return Utils::String::format(format.c_str(), first, second);
	}

	std::string formatText(const std::string& format, const std::string& value)
	{
		return Utils::String::format(format.c_str(), value.c_str());
	}

	// GuiChallengeText.cpp: describePeriod
	std::string oldPeriod(const Host& host, EsChallengeState state, int64_t days)
	{
		switch (es_challenge_period_text(state, days))
		{
		case EsChallengePeriodText::Coming:
			return formatTemplate(pluralMessage(host, EsUiPlural::StartsInDays, static_cast<int>(days)), static_cast<int>(days));
		case EsChallengePeriodText::Over:
			return tr(host, "Over");
		case EsChallengePeriodText::NoEnd:
			return tr(host, "No end date");
		case EsChallengePeriodText::LastDay:
			return tr(host, "Last day");
		case EsChallengePeriodText::DaysLeft:
			return formatTemplate(pluralMessage(host, EsUiPlural::DaysLeft, static_cast<int>(days)), static_cast<int>(days));
		}
		return "";
	}

	void comparePeriods()
	{
		static const int64_t DAYS[] = { -100000, -1, 0, 1, 2, 3, 29, 30, 100000, 1LL << 33 };
		for (const bool french : { true, false })
			for (const int state : { 0, 1, 2 })
				for (const int64_t days : DAYS)
				{
					Host host = { french };
					const EsUiTexts texts = hostOf(host);
					std::string found;
					es_challenge_period_message(static_cast<EsChallengeState>(state), days, &texts, &found, append);
					const std::string expected = oldPeriod(host, static_cast<EsChallengeState>(state), days);
					check(found == expected, "challenge period");
				}
	}

	// GuiChallenge.cpp: describe
	std::string oldSession(const Host& host, bool readable, bool saved, size_t valid, size_t runs, bool timed, int64_t best)
	{
		const EsChallengeSessionResult result = es_challenge_session_text(readable, saved, valid, runs, timed, best);
		if (result.kind == EsChallengeSessionText::NotReadable)
			return tr(host, "The score could not be read: the core does not give the memory of this game.");
		if (result.kind == EsChallengeSessionText::NotSaved)
			return tr(host, "Your score could not be saved: check the free space.");
		if (result.kind == EsChallengeSessionText::Score)
		{
			std::string shown;
			es_challenge_show_text(result.timed, result.score, &shown, append);
			return formatText(tr(host, result.timed ? "Your time: %s" : "Your score: %s"), shown);
		}
		if (result.kind == EsChallengeSessionText::DoesNotCount)
			return tr(host, "This game does not count: it was continued, or its settings were not the right ones.");
		return result.kind == EsChallengeSessionText::NoTime ? tr(host, "No time: only a finished race counts.") : tr(host, "No score this time.");
	}

	void compareSessions()
	{
		for (int round = 0; round < 2000; ++round)
		{
			const bool readable = below(2) != 0, saved = below(2) != 0, timed = below(2) != 0;
			const size_t valid = static_cast<size_t>(below(3)), runs = static_cast<size_t>(below(3));
			static const int64_t SCORES[] = { -123, 0, 1, 42, 5999, 6000, 12345 };
			const int64_t best = SCORES[below(7)];
			Host host = { below(2) != 0 };
			const EsUiTexts texts = hostOf(host);
			std::string found;
			es_challenge_session_message(readable, saved, valid, runs, timed, best, &texts, &found, append);
			check(found == oldSession(host, readable, saved, valid, runs, timed, best), "challenge session");
		}
	}

	// GuiChallengeScores.cpp: describeRun and the rank label
	std::string oldRun(const Host& host, const std::string& time, const std::string& seconds, bool finished, const std::string& refused, bool sent)
	{
		std::string details = time + " - " + seconds;
		const uint8_t suffixes = es_challenge_run_suffixes(finished, view(refused), sent);
		if (suffixes & ES_CHALLENGE_RUN_FINISHED)
			details += " - " + tr(host, "Game finished");
		if (suffixes & ES_CHALLENGE_RUN_CONTINUED)
			details += " - " + tr(host, "Does not count: continued");
		else if (suffixes & ES_CHALLENGE_RUN_WRONG_SETTINGS)
			details += " - " + tr(host, "Does not count: wrong settings");
		else if (suffixes & ES_CHALLENGE_RUN_SENT)
			details += " - " + tr(host, "Sent");
		return details;
	}

	void compareRuns()
	{
		static const std::vector<std::string> pieces = { "", "a", "é", " - ", "%", "\xff", "\n" };
		static const std::vector<std::string> refusals = { "", "continue", "settings", "other", "continue\0x" };
		for (int round = 0; round < 5000; ++round)
		{
			Host host;
			const EsUiTexts texts = hostOf(host);
			const std::string time = randomText(pieces, 5), seconds = randomText(pieces, 5);
			const std::string refused = refusals[static_cast<size_t>(below(static_cast<int>(refusals.size())))];
			const bool finished = below(2) != 0, sent = below(2) != 0;
			std::string found;
			es_challenge_run_message(view(time), view(seconds), finished, view(refused), sent, &texts, &found, append);
			check(found == oldRun(host, time, seconds, finished, refused, sent), "challenge run");

			const int64_t rank = (static_cast<int64_t>(below(1000)) - 500) * (below(2) == 0 ? 1 : 100000000LL);
			const std::string player = randomText(pieces, 5);
			std::string label;
			es_challenge_rank_label(rank, view(player), &label, append);
			check(label == std::to_string(rank) + ". " + player, "challenge rank label");
		}
	}

	// GuiOnline.cpp and GuiOnlineVersusDraw.cpp: the waiting plural
	std::string oldWaiting(const Host& host, int count)
	{
		return count > 0 ? formatTemplate(pluralMessage(host, EsUiPlural::PlayersWaiting, count), count) : "";
	}

	// GuiOnlineOpponentQuestion.cpp
	std::string oldPing(const std::string& connection, int ping)
	{
		return std::to_string(ping) + " ms, " + connection;
	}

	std::string oldSeconds(const Host& host, int seconds)
	{
		return formatTemplate(pluralMessage(host, EsUiPlural::SecondsToAnswer, seconds), seconds);
	}

	// GuiOnlineChallengesScores.cpp: drawResults
	std::vector<std::pair<std::string, std::string>> oldResults(const Host& host, bool timed, size_t runs, bool firstCounts, int64_t firstScore, const std::string& rank)
	{
		const bool hasScore = es_online_challenge_has_score(runs, firstCounts);
		std::string shown;
		if (hasScore)
			es_challenge_show_text(timed, firstScore, &shown, append);
		return {
			{ tr(host, timed ? "My best time" : "My best score"), hasScore ? shown : "-" },
			{ tr(host, "My rank"), rank.empty() ? "-" : rank },
			{ tr(host, "My games"), std::to_string(runs) },
		};
	}

	void addResult(void* out, EsText label, EsText value) noexcept
	{
		static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(label), text(value));
	}

	// GuiVersus.cpp: showScore
	std::string oldScore(const Host& host, const std::string& outcome, uint32_t won, uint32_t lost, uint32_t drawn)
	{
		const EsOnlineScoreInfo info = es_online_versus_score(won, lost, drawn);
		std::string text = outcome;
		if (info.played)
		{
			text += "\n\n" + Utils::String::format(tr(host, "Matches won: %i").c_str(), static_cast<int>(won));
			text += "\n" + Utils::String::format(tr(host, "Matches lost: %i").c_str(), static_cast<int>(lost));
			if (info.showDraws)
				text += "\n" + Utils::String::format(tr(host, "Draws: %i").c_str(), static_cast<int>(drawn));
		}
		return text;
	}

	// GuiOnlineRankingDraw.cpp
	std::string oldRankingResults(const Host& host, uint32_t won, uint32_t lost)
	{
		const EsRowLabel label = es_online_ranking_format(EsOnlineRankingFormat::Results);
		const std::string pattern = labelText(host, label);
		return formatInts(pattern, static_cast<int>(won), static_cast<int>(lost));
	}

	std::string oldRankingPlace(const Host& host, uint32_t place, uint32_t missing)
	{
		const EsOnlineRankingFormat format = place > 0 ? EsOnlineRankingFormat::Place : es_online_ranking_place_format(missing);
		const std::string pattern = labelText(host, es_online_ranking_format(format));
		return formatTemplate(pattern, static_cast<int>(place > 0 ? place : missing));
	}

	std::string oldRankingPoints(const Host& host, int32_t rating)
	{
		const std::string pattern = labelText(host, es_online_ranking_format(EsOnlineRankingFormat::Points));
		return formatTemplate(pattern, rating);
	}

	void compareOnline()
	{
		static const std::vector<std::string> pieces = { "", "a", "é", "100%", "a\0b", "\xff", ", ", "  " };
		for (int round = 0; round < 5000; ++round)
		{
			Host host = { below(2) != 0, false, false };
			const EsUiTexts texts = hostOf(host);
			const int count = below(20) - 3;
			std::string found;
			es_online_waiting_message(count, &texts, &found, append);
			check(found == oldWaiting(host, count), "online waiting");

			const int ping = below(70000) - 1000;
			const std::string connection = randomText(pieces, 4);
			std::string pingText;
			es_online_opponent_ping_message(ping, view(connection), &pingText, append);
			check(pingText == oldPing(connection, ping), "opponent ping");

			const int seconds = below(30) - 2;
			std::string answer;
			es_online_opponent_seconds_message(seconds, &texts, &answer, append);
			check(answer == oldSeconds(host, seconds), "opponent seconds");

			const bool timed = below(2) != 0, firstCounts = below(2) != 0;
			const size_t runs = static_cast<size_t>(below(4));
			const int64_t firstScore = static_cast<int64_t>(below(20000)) - 1000;
			const std::string rank = randomText(pieces, 3);
			std::vector<std::pair<std::string, std::string>> rows;
			es_online_challenge_result_rows(timed, runs, firstCounts, firstScore, view(rank), &texts, &rows, addResult);
			check(rows == oldResults(host, timed, runs, firstCounts, firstScore, rank), "challenge results");

			const uint32_t won = static_cast<uint32_t>(generator());
			const uint32_t lost = static_cast<uint32_t>(generator());
			const uint32_t drawn = static_cast<uint32_t>(below(5));
			const EsOnlineScoreInfo info = es_online_versus_score(won, lost, drawn);
			const std::string outcome = labelText(host, es_online_versus_score_text(info.outcome));
			std::string scoreText;
			es_online_versus_score_message(view(outcome), won, lost, drawn, &texts, &scoreText, append);
			check(scoreText == oldScore(host, outcome, won, lost, drawn), "versus score");

			std::string results;
			es_online_ranking_results(won, lost, &texts, &results, append);
			check(results == oldRankingResults(host, won, lost), "ranking results");

			const uint32_t place = static_cast<uint32_t>(below(3) == 0 ? 0 : 1 + below(500));
			const uint32_t missing = static_cast<uint32_t>(below(5));
			std::string placeText;
			es_online_ranking_place(place, missing, &texts, &placeText, append);
			check(placeText == oldRankingPlace(host, place, missing), "ranking place");

			const int32_t rating = static_cast<int32_t>(below(20000)) - 10000;
			std::string points;
			es_online_ranking_points(rating, &texts, &points, append);
			check(points == oldRankingPoints(host, rating), "ranking points");
		}
		check(oldWaiting(Host{}, 0).empty() && oldWaiting(Host{}, -1).empty(), "waiting empty");
	}

	// GuiThemeInstaller.cpp, InstallerChoices.cpp and GuiGameOptionsCollections.cpp
	std::string blockName(int round)
	{
		if (round == 0)
			return "";
		if (round == 1)
			return std::string(2000, 'q');
		if (round == 2)
			return std::string(1013, 'r');
		static const std::vector<std::string> pieces = { "", "a", "é", "%s", "a\0b", "\xff" };
		return randomText(pieces, 4);
	}

	void sayPiece(void* out, EsRowLabel piece) noexcept
	{
		auto* context = static_cast<std::pair<const Host*, std::string>*>(out);
		context->second += labelText(*context->first, piece);
	}

	void comparePages()
	{
		Host host;
		const EsUiTexts texts = hostOf(host);
		const EsRowLabel empty = es_installer_empty_label();
		check(empty.isTranslated && text(empty.text) == "No items", "installer empty");
		check(tr(host, text(empty.text)) == "Aucun élément", "installer empty translation");

		static const std::vector<std::string> pieces = { "", "a", "é", "%s", "a\0b", "\xff", " : ", "  " };
		for (int round = 0; round < 5000; ++round)
		{
			const std::string name = randomText(pieces, 4), error = randomText(pieces, 4);
			const int code = below(2);
			std::pair<const Host*, std::string> said(&host, "");
			es_theme_remove_text(view(name), view(error), code, &said, sayPiece);
			const std::string expected = code == 0 ? name + " : " + tr(host, "THEME UNINSTALLED SUCCESSFULLY") : tr(host, "AN ERROR OCCURRED") + ": " + error;
			check(said.second == expected, "theme remove");

			const std::string queueName = blockName(round);
			std::string queueText;
			es_installer_queue_message(view(queueName), &texts, &queueText, append);
			std::string buffer(1024, '\0');
			const std::string queueFormat = tr(host, "'%s' ADDED TO DOWNLOAD QUEUE");
			snprintf(buffer.data(), buffer.size(), queueFormat.c_str(), queueName.c_str());
			check(queueText == std::string(buffer.c_str()), "queue message");

			const std::string label = round % 3 == 0 ? "ADD TO %s" : (round % 3 == 1 ? "REMOVE FROM %s" : "PICKER");
			const bool labelTranslated = round % 3 != 2 && below(2) != 0;
			const std::string target = round % 2 == 0 ? randomText(pieces, 4) : std::string(1100, 't');
			const bool targetTranslated = below(2) != 0;
			std::string entry;
			es_game_collection_entry_message(view(label), labelTranslated, view(target), targetTranslated, &texts, &entry, append);
			const std::string entryFormat = labelTranslated ? tr(host, label) : label;
			const std::string entryTarget = targetTranslated ? tr(host, target) : target;
			std::vector<char> entryBuffer(1024);
			snprintf(entryBuffer.data(), entryBuffer.size(), entryFormat.c_str(), entryTarget.c_str());
			check(entry == std::string(entryBuffer.data()), "collection entry");
		}
	}

	// GuiKeyMappingEditorList.cpp and GuiControllersSettingsPlayers.cpp
	void keyDisplayName(void*, EsText name, void* out, EsAppend add) noexcept
	{
		const std::string words = text(name);
		const std::string result = words == "a" ? "south" : (words == "b" ? "east" : words);
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	void keyPicture(void*, EsText name, void* out, EsAppend add) noexcept
	{
		const std::string result = ":/help/" + text(name) + ".svg";
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	void addPicture(void* out, EsText picture) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(picture));
	}

	void compareKeys()
	{
		static const std::vector<std::string> labels = { "", "start", "left trigger", "D-PAD UP", "é", "a\0b", "\xff", "x y" };
		static const std::vector<std::string> names = { "a", "b", "up", "start", "l2", "é", "a\0b" };
		static const std::vector<std::string> chosenPieces = { "", "Xbox 360", "é", "a\0b", "\xff" };
		for (int round = 0; round < 3000; ++round)
		{
			Host host;
			const size_t count = static_cast<size_t>(below(4));
			std::vector<std::string> buttonNames, buttonLabels, buttonPictures;
			std::vector<EsUiKeyButton> buttons;
			buttonNames.reserve(count);
			buttonLabels.reserve(count);
			buttonPictures.reserve(count);
			for (size_t i = 0; i < count; ++i)
			{
				buttonNames.push_back(names[static_cast<size_t>(below(static_cast<int>(names.size())))]);
				buttonLabels.push_back(labels[static_cast<size_t>(below(static_cast<int>(labels.size())))]);
				buttonPictures.push_back(round % 5 == 0 ? "" : randomText({ ":/help/a.svg", "x", "é" }, 2));
				buttons.push_back({ view(buttonNames.back()), view(buttonLabels.back()), view(buttonPictures.back()) });
			}
			const EsUiKeySignsHost keyHost = { &host, keyDisplayName, keyPicture, joystickCallback };
			std::string label;
			std::vector<std::string> pictures;
			es_key_mapping_signs(buttons.data(), buttons.size(), &keyHost, &label, append, &pictures, addPicture);
			std::string expectedLabel;
			std::vector<std::string> expectedPictures;
			for (size_t i = 0; i < count; ++i)
			{
				const bool isMoving = buttonLabels[i].empty();
				const std::string words = isMoving ? (buttonNames[i] == "a" ? "south" : (buttonNames[i] == "b" ? "east" : buttonNames[i])) : buttonLabels[i];
				if (i > 0)
					expectedLabel += " + ";
				expectedLabel += Utils::String::toUpper(joystickText(host, std::string(words.c_str())));
				expectedPictures.push_back(isMoving ? ":/help/" + buttonNames[i] + ".svg" : buttonPictures[i]);
			}
			check(label == expectedLabel, "key signs label");
			check(pictures == expectedPictures, "key signs pictures");

			static const int32_t players[] = { 0, 1, 6, 7, -1, -2, 1000, -2000 };
			for (const int32_t player : players)
			{
				const EsUiTexts texts = hostOf(host);
				std::string title;
				es_controller_player_title(player, &texts, &title, append);
				check(title == formatTemplate(tr(host, "P%i'S CONTROLLER"), player + 1), "controller title");
				const std::string chosen = randomText(chosenPieces, 3);
				std::string missing;
				es_controller_missing_label(view(chosen), &texts, &missing, append);
				check(missing == chosen + " (" + tr(host, "NOT CONNECTED") + ")", "controller missing");
			}
		}
	}

	// GuiScraperAccounts.cpp
	void compareAccounts()
	{
		for (int round = 0; round < 5000; ++round)
		{
			Host host = { below(2) != 0 };
			const EsUiTexts texts = hostOf(host);
			const size_t count = static_cast<size_t>(below(10));
			std::vector<uint8_t> configured(count);
			for (uint8_t& flag : configured)
				flag = below(2) != 0 ? 1 : 0;
			const int configuredCount = static_cast<int>(std::ranges::count_if(configured, [](uint8_t flag)
			    { return flag != 0; }));
			std::string found;
			es_scraper_accounts_state(configured.data(), configured.size(), &texts, &found, append);
			const std::string expected = configuredCount == 0 ? tr(host, "NOT CONFIGURED") : formatInts(pluralMessage(host, EsUiPlural::Accounts, configuredCount), configuredCount, static_cast<int>(configured.size()));
			check(found == expected, "scraper accounts");
		}
	}

	// SystemViewCursorMove.cpp: informationText
	std::string oldInfo(const Host& host, int kind, int32_t count)
	{
		switch (kind)
		{
		case 0:
			return tr(host, "CONFIGURATION");
		case 1:
			return std::to_string(count);
		case 2:
		case 3:
		case 4:
		{
			const EsUiPlural plural = kind == 2 ? EsUiPlural::Collections : (kind == 3 ? EsUiPlural::Items : EsUiPlural::Games);
			std::vector<char> buffer(256);
			snprintf(buffer.data(), buffer.size(), pluralMessage(host, plural, count).c_str(), count);
			return std::string(buffer.data());
		}
		default:
			return "";
		}
	}

	void compareInfo()
	{
		static const int32_t COUNTS[] = { -100000, -1, 0, 1, 2, 7, 100000 };
		for (const bool longItems : { false, true })
			for (int kind = 0; kind <= 5; ++kind)
				for (const int32_t count : COUNTS)
				{
					Host host = { true, longItems, false };
					const EsUiTexts texts = hostOf(host);
					std::string found;
					es_systems_information_text(static_cast<uint8_t>(kind), count, &texts, &found, append);
					check(found == oldInfo(host, kind, count), "system information");
				}
	}

	// DetailedContainerFolder.cpp: showFolderDescription
	void compareFolders()
	{
		static const std::vector<std::string> pieces = { "", "a", "é", "a\0b", "\xff", "%s", "\n" };
		for (int round = 0; round < 3000; ++round)
		{
			Host host = { true, false, round % 20 == 0 };
			const EsUiTexts texts = hostOf(host);
			const size_t count = static_cast<size_t>(below(8));
			std::vector<std::string> names;
			for (size_t i = 0; i < count; ++i)
				names.push_back(round % 7 == 0 && i == 0 ? std::string(2200, 'z') : randomText(pieces, 4));
			const auto views = Utils::RustText::views(names);
			std::string found;
			es_folder_description({ views.data(), views.size() }, &texts, &found, append);
			std::string list;
			es_folder_games({ views.data(), views.size() }, &list, append);
			std::vector<char> buffer(2048);
			snprintf(buffer.data(), buffer.size(), pluralMessage(host, EsUiPlural::FolderGames, static_cast<int>(names.size())).c_str(), static_cast<int>(names.size()), list.c_str());
			check(found == std::string(buffer.data()), "folder description");
		}
	}

	// GuiFavoriteMusicSelector.cpp: the name without its extension
	void compareSongNames()
	{
		static const std::vector<std::string> names = { "", ".", "..", ".mp3", "a.mp3", "a.b.mp3", "noext", "a/b", "/x/y/", "é.mp3", "\xff.mp3", "a.mp3/" };
		for (int round = 0; round < 10000; ++round)
		{
			const std::string path = randomText(names, 4);
			std::string found;
			es_song_name(view(path), &found, append);
			const std::string file = text(es_path_file_name(view(path)));
			const size_t dot = file.find_last_of('.');
			const std::string expected = file.substr(0, dot);
			check(found == expected, "song name");
		}
	}
}   // namespace

int main()
{
	comparePeriods();
	compareSessions();
	compareRuns();
	compareOnline();
	comparePages();
	compareKeys();
	compareAccounts();
	compareInfo();
	compareFolders();
	compareSongNames();
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
