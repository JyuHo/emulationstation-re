// Compares what the pages and dialogs of RomM say in Rust with the C++ code they replaced: GuiRommBios.cpp,
// GuiRommSaves.cpp, GuiRommPairing.cpp, GuiRommSettings{Connection,Pairing,Server,Switches,Library,Media,Rows}.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_romm_page.h"
#include "es_rust_romm_pages.h"
#include "es_rust_ui_finish.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <set>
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

	std::string upper(std::string value)
	{
		value.resize(es_text_upper(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	std::string lower(std::string value)
	{
		value.resize(es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	struct Pieces
	{
		std::string text;
		std::vector<std::string> translated;
	};

	void appendPiece(void* out, EsRowLabel piece)
	{
		auto& result = *static_cast<Pieces*>(out);
		const std::string words = text(piece.text);
		result.text += words;
		if (piece.isTranslated)
			result.translated.push_back(words);
	}

	void compareAccountAndSync()
	{
		static const std::vector<std::string> pieces = { "a", "é", "ann", " " };
		const bool paired = below(2) != 0;
		const std::string username = below(3) == 0 ? "" : randomText(pieces, 3);
		std::string expected = !paired ? "NOT PAIRED" : (username.empty() ? "PAIRED" : "PAIRED AS " + username);
		Pieces found;
		es_romm_account_text(paired, view(username), &found, appendPiece);
		check(found.text == expected, "account text");
		check(found.translated.size() == 1, "the account label is translated");

		const std::string state = below(3) == 0 ? "" : randomText(pieces, 3);
		Pieces sync;
		es_romm_sync_text(view(state), &sync, appendPiece);
		check(sync.text == (state.empty() ? "NOT SYNCHRONIZED" : state), "sync state");
	}

	void compareGamesAndDescription()
	{
		const size_t count = static_cast<size_t>(below(100000));
		const bool smart = below(2) != 0;
		Pieces games, description;
		es_romm_games_text(count, &games, appendPiece);
		check(games.text == std::to_string(count) + " GAMES", "games count");
		check(games.translated == std::vector<std::string>{ "GAMES" }, "games count is translated");

		es_romm_switch_description(count, smart, &description, appendPiece);
		const std::string expected = std::to_string(count) + " GAMES" + (smart ? " - SMART COLLECTION" : "");
		check(description.text == expected, "switch description");
		check(description.translated.size() == (smart ? 2u : 1u), "switch description is translated");
	}

	void compareBios()
	{
		const int downloaded = below(20) - 2, notAvailable = below(5) - 1, failed = below(5) - 1;
		std::string expected = "BIOS FILES DOWNLOADED FROM ROMM: " + std::to_string(downloaded);
		if (notAvailable > 0)
			expected += "\nMISSING BIOS FILES NOT ON ROMM: " + std::to_string(notAvailable);
		if (failed > 0)
			expected += "\nFAILED DOWNLOADS: " + std::to_string(failed);
		Pieces result;
		es_romm_bios_result(downloaded, notAvailable, failed, &result, appendPiece);
		check(result.text == expected, "bios result");

		const size_t count = static_cast<size_t>(below(1000));
		Pieces question;
		es_romm_bios_all_question(count, &question, appendPiece);
		check(question.text == std::to_string(count) + " FIRMWARE FILES\nDOWNLOAD THEM TO THE BIOS FOLDER?", "bios question");

		Pieces notification;
		es_romm_bios_downloaded_notification(downloaded, &notification, appendPiece);
		check(notification.text == "BIOS FILES DOWNLOADED FROM ROMM (" + std::to_string(downloaded) + ")", "bios notification");

		static const std::vector<std::string> pieces = { "a", "é", " ", "file.bin", "\xC3" };
		const std::string file = randomText(pieces, 4);
		const bool firmware = below(2) != 0;
		Pieces progress;
		es_romm_bios_progress(view(file), firmware, &progress, appendPiece);
		check(progress.text == std::string(firmware ? "FIRMWARE FROM ROMM" : "BIOS FROM ROMM") + "\r\n" + file, "bios progress");
	}

	void compareSaves()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "Game", "today" };
		const std::string name = randomText(pieces, 4), remote = below(2) ? randomText(pieces, 3) : "", local = below(2) ? randomText(pieces, 3) : "";
		const int count = below(5) - 1;
		std::string expected = "SAVE CONFLICT\n" + name + "\n";
		if (count > 1)
			expected += std::to_string(count) + " SAVE SLOTS";
		else
			expected += "THIS GAME WAS SAVED ON ANOTHER DEVICE.";
		if (!remote.empty())
			expected += "\nCLOUD: " + remote;
		if (!local.empty())
			expected += "\nTHIS DEVICE: " + local;
		Pieces conflict;
		es_romm_save_conflict(view(name), count, view(remote), view(local), &conflict, appendPiece);
		check(conflict.text == expected, "save conflict");

		const std::string message = below(2) ? randomText(pieces, 3) : "";
		Pieces error;
		es_romm_save_error(view(message), &error, appendPiece);
		check(error.text == (message.empty() ? "THE SAVES COULD NOT BE SYNCHRONIZED." : message), "save error");
	}

	void compareConnectionAndPairing()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "5.1", "oops" };
		const bool reachable = below(2) != 0, supports = below(2) != 0;
		const std::string version = below(3) == 0 ? "" : randomText(pieces, 3), error = randomText(pieces, 3);
		std::string expected;
		if (!reachable)
			expected = "UNABLE TO REACH THE ROMM SERVER\n" + error;
		else
			expected = "ROMM SERVER REACHABLE\nVERSION: " + (version.empty() ? std::string("UNKNOWN") : version) + "\n" + (supports ? "DEVICE PAIRING IS AVAILABLE" : "USE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE");
		Pieces connection;
		es_romm_connection_text(reachable, view(version), supports, view(error), &connection, appendPiece);
		check(connection.text == expected, "connection text");

		Pieces waiting;
		es_romm_pairing_waiting(view(error), &waiting, appendPiece);
		check(waiting.text == "SCAN THE CODE WITH YOUR PHONE, OR OPEN\n" + error + "\nWAITING FOR APPROVAL...", "pairing waiting");

		Pieces failed;
		es_romm_pairing_failed(view(error), &failed, appendPiece);
		check(failed.text == "PAIRING FAILED\n" + error, "pairing failed");

		static const EsRommPairing states[] = { EsRommPairing::Waits, EsRommPairing::Paired, EsRommPairing::Denied, EsRommPairing::Expired, EsRommPairing::Failed };
		const EsRommPairing state = states[below(static_cast<int>(std::size(states)))];
		const bool expectedShown = state != EsRommPairing::Paired;
		std::string expectedFailure;
		if (state == EsRommPairing::Denied)
			expectedFailure = "THE PAIRING REQUEST WAS DENIED";
		else if (state == EsRommPairing::Failed)
			expectedFailure = error;
		else if (state != EsRommPairing::Paired)
			expectedFailure = "THE PAIRING CODE EXPIRED";
		Pieces failure;
		check(es_romm_pairing_failure(state, view(error), &failure, appendPiece) == expectedShown, "pairing failure shown");
		check(failure.text == expectedFailure, "pairing failure text");

		const bool paired = below(2) != 0, same = below(2) != 0;
		check(es_romm_server_change_needs_confirm(paired, same) == (paired && !same), "server change confirmation");
		const bool library = below(2) != 0, changed = below(2) != 0;
		check(es_romm_media_should_follow(library, changed) == (library && changed), "media follow");
	}

	void compareSwitches()
	{
		// Distinct lower-case labels, so the unstable sort of the old code and the stable sort agree.
		const char* words[] = { "Arcade", "SEGA", "nintendo", "Été", "atari", "Sony", "gba", "Megadrive" };
		std::vector<std::string> labels;
		for (int count = below(8); count > 0; --count)
			labels.push_back(std::string(words[below(static_cast<int>(std::size(words)))]) + std::to_string(count));

		std::vector<std::string> expected = labels;
		std::ranges::sort(expected, {}, [](const std::string& label)
		    { return lower(label); });

		const auto views = Utils::RustText::views(labels);
		std::vector<size_t> order;
		es_romm_switches_order({ views.data(), views.size() }, &order, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		std::vector<std::string> found;
		for (const size_t place : order)
			found.push_back(labels[place]);
		check(found == expected, "switch order");

		static const char* keys[] = { "b", "a", "c", "é", "d" };
		std::set<std::string> before;
		for (int count = below(5); count > 0; --count)
			before.insert(keys[below(static_cast<int>(std::size(keys)))]);
		std::vector<std::pair<std::string, bool>> states;
		for (int count = below(5); count > 0; --count)
			states.emplace_back(keys[below(static_cast<int>(std::size(keys)))], below(2) != 0);
		const bool wanted = below(2) != 0;

		std::set<std::string> expectedSet = before;
		for (const auto& [key, isOn] : states)
		{
			if (isOn == wanted)
				expectedSet.insert(key);
			else
				expectedSet.erase(key);
		}
		std::vector<std::string> beforeList(before.cbegin(), before.cend());
		const auto keyViews = Utils::RustText::views(beforeList);
		std::vector<EsRommState> stateViews;
		for (const auto& [key, isOn] : states)
			stateViews.push_back({ view(key), isOn });
		std::set<std::string> foundSet;
		es_romm_switches_with_state({ keyViews.data(), keyViews.size() }, stateViews.data(), stateViews.size(), wanted, &foundSet, [](void* out, EsText key)
		    { static_cast<std::set<std::string>*>(out)->insert(text(key)); });
		check(foundSet == expectedSet, "switches with state");
	}
	// What the settings say of the play time and of the saves, GuiRommSettingsSetupLibrary.cpp before #492
	void compareRights()
	{
		std::set<std::string> granted;
		std::string scopes;
		for (const char* scope : { "roms.user.write", "assets.write", "devices.read", "devices.write", "roms.user", "devices" })
			if (below(3) != 0)
			{
				granted.insert(scope);
				scopes += (scopes.empty() ? "" : ",") + std::string(scope);
			}
		const auto has = [&granted](const char* scope)
		{ return granted.count(scope) > 0; };
		const bool isRefused = below(2) != 0;

		std::string play = "Send the play time of RomM games to RomM.";
		if (!scopes.empty() && !has("roms.user.write"))
			play = "Pair this device again to allow it.";
		else if (isRefused)
			play = "Refused by RomM: pair this device again.";
		check(text(es_romm_about_play_time(view(scopes), isRefused).text) == play, "play time with " + scopes);

		std::string saves = "Save files and save states follow you between devices.";
		if (!scopes.empty() && (!has("assets.write") || !has("devices.read") || !has("devices.write")))
			saves = "Pair this device again to allow it.";
		check(text(es_romm_about_saves(view(scopes)).text) == saves, "saves with " + scopes);
	}

	// The answers while the player approves the pairing, GuiRommPairing.cpp before #492
	void comparePairing()
	{
		int interval = 1 + below(10);
		int transientErrors = 0;
		EsRommPace pace = { interval, 0 };
		for (int i = 0; i < 12; ++i)
		{
			const auto answer = static_cast<EsRommAnswer>(below(20) == 0 ? below(6) : (below(2) != 0 ? 0 : (below(2) != 0 ? 1 : 5)));
			EsRommPairing expected = EsRommPairing::Waits;
			switch (answer)
			{
			case EsRommAnswer::Pending:
				transientErrors = 0;
				break;
			case EsRommAnswer::SlowDown:
				transientErrors = 0;   // since #492: it is an answer, so the connection works
				interval += 5;
				break;
			case EsRommAnswer::Approved:
				expected = EsRommPairing::Paired;
				break;
			case EsRommAnswer::Denied:
				expected = EsRommPairing::Denied;
				break;
			case EsRommAnswer::Expired:
				expected = EsRommPairing::Expired;
				break;
			case EsRommAnswer::Failed:
				if (++transientErrors >= 3)
					expected = EsRommPairing::Failed;
				break;
			}
			const EsRommPairing now = es_romm_pairing_follow(&pace, answer);
			check(now == expected && pace.interval == interval, "answer " + std::to_string(static_cast<int>(answer)) + " of the pairing");
			if (expected != EsRommPairing::Waits)
				return;
		}
	}

	// The places of the pairing window and the choices of the dialogs, in v4.0.0
	void compareWindows()
	{
		const float width = static_cast<float>(320 + below(4000)), height = static_cast<float>(240 + below(2000));
		const bool isSmall = below(2) != 0;
		const float expectedWidth = width * (isSmall ? 0.95f : 0.6f), expectedHeight = height * (isSmall ? 0.95f : 0.85f);
		const EsRommPairingPlacement place = es_romm_pairing_placement(width, height, isSmall);
		check(place.width == expectedWidth && place.height == expectedHeight && place.x == (width - expectedWidth) / 2.0f && place.y == (height - expectedHeight) / 2.0f, "placement of the pairing");

		const float title = static_cast<float>(below(90)), message = static_cast<float>(below(60)), buttons = static_cast<float>(below(200));
		const EsRommPairingRows rows = es_romm_pairing_rows(expectedHeight, title, message, buttons);
		const float titleHeight = title * 1.5f, messageHeight = message * 4.4f;
		check(rows.row0 == titleHeight / expectedHeight && rows.row2 == messageHeight / expectedHeight && rows.row3 == buttons / expectedHeight, "rows of the pairing");

		const bool first = below(2) != 0, second = below(2) != 0;
		check(es_romm_download_result(first, second) == (first ? EsRommDownloadResult::Ok : (second ? EsRommDownloadResult::Cancelled : EsRommDownloadResult::Error)), "end of a download");
		check(es_romm_bios_should_check(first, second) == (first && second), "BIOS to check");
		check(es_romm_saves_should_check(first, second) == (first && second), "saves to check");
		check(es_romm_pairing_plan(first, second) == (!first ? EsRommPairingPlan::Unreachable : (!second ? EsRommPairingPlan::Code : EsRommPairingPlan::Pairing)), "way to pair");
		// Romm::SaveCheck: Ready, Conflict, Failed
		const int saves = below(3);
		check(es_romm_save_action(static_cast<uint8_t>(saves)) == (saves == 0 ? EsRommSaveAction::Resume : (saves == 1 ? EsRommSaveAction::AskConflict : EsRommSaveAction::Error)), "what follows the check of the saves");

		const std::string token = below(2) != 0 ? "token" : "", paired = below(2) != 0 ? "http://a" : "", base = below(2) != 0 ? "http://a" : "http://b";
		check(es_romm_should_clear_token(view(token), view(paired), view(base)) == (!token.empty() && paired != base), "token of another server");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
	{
		compareAccountAndSync();
		compareGamesAndDescription();
		compareBios();
		compareSaves();
		compareConnectionAndPairing();
		compareSwitches();
		compareRights();
		comparePairing();
		compareWindows();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
