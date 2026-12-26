// Compares what the views show about a game in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGameDetails.h"

#include "es_rust_game_details.h"
#include "utils/RustTexts.h"

#include <array>
#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	EsGameAnswer answer(bool isTrue)
	{
		return isTrue ? EsGameAnswer::Yes : EsGameAnswer::No;
	}

	// As GameBadges.cpp asks for them
	EsGameAnswer ask(const OldGameDetails::Game& game, EsGameFact fact)
	{
		const bool hasSeveral = game.isCollection || !game.isGameSystem;
		switch (fact)
		{
		case EsGameFact::KidGame:
			return answer(game.kid);
		case EsGameFact::GunGame:
			return answer(game.gun);
		case EsGameFact::WheelGame:
			return answer(game.wheel);
		case EsGameFact::TrackballGame:
			return answer(game.trackball);
		case EsGameFact::SpinnerGame:
			return answer(game.spinner);
		case EsGameFact::Achievements:
			return es_game_service(game.achievementsSetting, game.achievementsSupported, hasSeveral, game.hasCheevos);
		case EsGameFact::Netplay:
			return es_game_service(game.netplaySetting, game.netplaySupported, hasSeveral, game.isNetplay);
		case EsGameFact::Favorite:
			return answer(game.favorite);
		case EsGameFact::Hidden:
			return answer(game.hidden);
		case EsGameFact::Manual:
			return answer(game.manual || game.magazine);
		case EsGameFact::Map:
			return answer(game.map);
		case EsGameFact::SaveStates:
			return game.supportsSaveStates ? answer(game.hasSaveStates) : EsGameAnswer::None;
		}
		return EsGameAnswer::None;
	}

	void badges()
	{
		std::array<bool, 20> facts;
		for (bool& fact : facts)
			fact = below(2) == 0;
		const auto& f = facts;
		const OldGameDetails::Game game = { f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], f[12], f[13], f[14], f[15], f[16], f[17], f[18], f[19] };

		const auto old = OldGameDetails::updateIcons(game);
		EsGameBadge badge = {};
		size_t count = 0;
		for (; es_game_badge(count, &badge); ++count)
		{
			const std::string name = Utils::RustText::text(badge.name);
			check(count < old.size() && old[count].first == name, "order of the badges: " + name);
			check(count < old.size() && old[count].second == es_game_badge_is_visible(badge.when, ask(game, badge.fact)), "badge " + name);
		}
		check(count == old.size(), "number of badges");
	}

	void pictures()
	{
		const auto old = OldGameDetails::pictures();
		EsGamePicture picture = {};
		size_t count = 0;
		for (; es_game_picture(count, &picture); ++count)
		{
			const std::string name = Utils::RustText::text(picture.name);
			check(count < old.size() && old[count].first == name, "order of the pictures: " + name);
			check(count < old.size() && old[count].second == std::vector<uint8_t>(picture.ids, picture.ids + picture.count), "picture " + name);
		}
		check(count == old.size(), "number of pictures");

		for (const bool isVideoView : { true, false })
			for (const bool hasThumbnail : { true, false })
				for (const std::string image : { "", "image" })
					for (const std::string thumbnail : { "", "thumbnail" })
					{
						const EsGameMainPicture kind = es_game_main_picture(isVideoView, hasThumbnail);
						std::string shown = kind == EsGameMainPicture::Thumbnail ? "" : image;
						if (shown.empty() && kind != EsGameMainPicture::Image)
							shown = thumbnail;
						check(shown == OldGameDetails::updateMedia(isVideoView, hasThumbnail, image, thumbnail), "main picture");
					}
	}

	void folder()
	{
		static const std::string names[] = { "Sonic", "", "Été", "- x", "a\nb" };
		std::vector<std::string> games;
		for (int i = below(10); i > 0; --i)
			games.push_back(names[below(5)]);
		const auto views = Utils::RustText::views(games);
		std::string text;
		es_folder_games({ views.data(), views.size() }, &text, Utils::RustText::append);
		check(text == OldGameDetails::folderGames(games), "games of a folder");
	}

	void extras()
	{
		static const std::string folders[] = { "/themes/x", "/themes/x/", "/themes/x.xml", "./x", "", ".xml" };
		static const std::string stems[] = { "Sonic (USA)", "", "a.b" };
		static const std::string crcs[] = { "", "12ABCD34" };
		const std::string folder = folders[below(6)];
		const std::string stem = stems[below(3)];
		const std::string crc = crcs[below(2)];

		std::vector<std::string> files;
		es_game_extras_files(Utils::RustText::view(folder), Utils::RustText::view(stem), Utils::RustText::view(crc), &files, Utils::RustText::addItem);
		std::vector<std::string> existing;
		for (const std::string& file : files)
			if (below(3) == 0)
				existing.push_back(file);
		if (below(2) == 0)
			existing.push_back(folder);

		const auto found = std::find_first_of(files.cbegin(), files.cend(), existing.cbegin(), existing.cend());
		check((found == files.cend() ? "" : *found) == OldGameDetails::loadThemedExtras(folder, stem, crc, existing), "extras of " + folder + " for " + stem + " " + crc);
	}

	void labels()
	{
		const float screen[2] = { static_cast<float>(320 + below(3600)), static_cast<float>(240 + below(2000)) };
		std::vector<float> heights;
		for (int i = 2 + below(12); i > 0; --i)
			heights.push_back(static_cast<float>(below(2000)) / 17.0f);

		std::vector<std::array<float, 2>> places(heights.size());
		es_game_label_places(screen, heights.data(), reinterpret_cast<float(*)[2]>(places.data()), places.size());
		const auto old = OldGameDetails::initMDLabels({ screen[0], screen[1] }, heights);
		for (size_t i = 0; i < places.size(); ++i)
			check(places[i][0] == old[i].x && places[i][1] == old[i].y, "place of a name");
		check(es_game_value_width(screen, heights[0]) == OldGameDetails::valueWidth({ screen[0], screen[1] }, heights[0]), "width of a value");
	}
}   // namespace

int main()
{
	pictures();
	for (int i = 0; i < 100000; ++i)
	{
		badges();
		folder();
		extras();
		labels();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
