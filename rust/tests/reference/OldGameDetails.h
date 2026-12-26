#pragma once

// The parts of DetailedContainer that chose what is shown before the Rust port, for game_details_parity_tests.cpp:
// updateIcons, updateMedia, updateDetailsForFolder, loadThemedExtras, initMDLabels and initMDValues.

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace OldGameDetails
{
	// What the methods of the game, of its system and of the settings answered
	struct Game
	{
		bool kid, gun, wheel, trackball, spinner, favorite, hidden, manual, magazine, map;
		bool supportsSaveStates, hasSaveStates;
		bool achievementsSetting, achievementsSupported, hasCheevos;
		bool netplaySetting, netplaySupported, isNetplay;
		bool isCollection, isGameSystem;
	};

	// The badges in the order in which the theme loaded them, and whether each one was visible
	inline std::vector<std::pair<std::string, bool>> updateIcons(const Game& game)
	{
		const bool hasManualOrMagazine = game.manual || game.magazine;
		const bool systemHasCheevos = game.achievementsSetting && (game.achievementsSupported || game.isCollection || !game.isGameSystem);
		const bool systemHasNetplay = game.netplaySetting && (game.netplaySupported || game.isCollection || !game.isGameSystem);
		bool hasSaveState = false;
		if (game.supportsSaveStates)
			hasSaveState = game.hasSaveStates;

		return {
			{ "md_kidgame", game.kid },
			{ "md_notkidgame", !game.kid },
			{ "md_gungame", game.gun },
			{ "md_notgungame", !game.gun },
			{ "md_wheelgame", game.wheel },
			{ "md_notwheelgame", !game.wheel },
			{ "md_trackballgame", game.trackball },
			{ "md_nottrackballgame", !game.trackball },
			{ "md_spinnergame", game.spinner },
			{ "md_notspinnergame", !game.spinner },
			{ "md_cheevos", systemHasCheevos && game.hasCheevos },
			{ "md_notcheevos", systemHasCheevos && !game.hasCheevos },
			{ "md_netplay", systemHasNetplay && game.isNetplay },
			{ "md_notnetplay", systemHasNetplay && !game.isNetplay },
			{ "md_favorite", game.favorite },
			{ "md_notfavorite", !game.favorite },
			{ "md_hidden", game.hidden },
			{ "md_manual", hasManualOrMagazine },
			{ "md_nomanual", !hasManualOrMagazine },
			{ "md_map", game.map },
			{ "md_nomap", !game.map },
			{ "md_savestate", game.supportsSaveStates && hasSaveState },
			{ "md_nosavestate", game.supportsSaveStates && !hasSaveState },
		};
	}

	// The numbers of MetaDataId
	enum MetaDataId : uint8_t
	{
		Image = 5,
		Marquee = 7,
		Thumbnail = 8,
		FanArt = 26,
		TitleShot = 27,
		Cartridge = 28,
		BoxArt = 31,
		Wheel = 32,
		Mix = 33,
		BoxBack = 37
	};

	// "md_boxback_only" was there twice, which drew the same picture two times
	inline std::vector<std::pair<std::string, std::vector<uint8_t>>> pictures()
	{
		return {
			{ "md_marquee", { Marquee, Wheel } },
			{ "md_fanart", { FanArt, TitleShot, Image } },
			{ "md_titleshot", { TitleShot, Image } },
			{ "md_boxart", { BoxArt, Thumbnail } },
			{ "md_wheel", { Wheel, Marquee } },
			{ "md_cartridge", { Cartridge } },
			{ "md_boxback", { BoxBack } },
			{ "md_mix", { Mix, Image, Thumbnail } },
			{ "md_image_only", { Image } },
			{ "md_thumbnail_only", { Thumbnail } },
			{ "md_marquee_only", { Marquee } },
			{ "md_wheel_only", { Wheel } },
			{ "md_fanart_only", { FanArt } },
			{ "md_titleshot_only", { TitleShot } },
			{ "md_boxart_only", { BoxArt } },
			{ "md_boxback_only", { BoxBack } },
			{ "md_cartridge_only", { Cartridge } },
			{ "md_mix_only", { Mix } }
		};
	}

	// The path of the main picture
	inline std::string updateMedia(bool isVideoView, bool hasThumbnail, const std::string& image, const std::string& thumbnail)
	{
		const std::string imagePath = image.empty() ? thumbnail : image;
		std::string shown;
		if (hasThumbnail)
		{
			if (isVideoView)
				shown = image;
		}

		if (isVideoView && !hasThumbnail)
			shown = thumbnail;
		else if (!isVideoView)
			shown = imagePath;
		return shown;
	}

	inline std::string folderGames(const std::vector<std::string>& games)
	{
		std::vector<std::string> gamesList;
		for (const auto& child : games)
		{
			gamesList.push_back("- " + child);
			if (gamesList.size() == 6)
				break;
		}
		return "\n" + Utils::String::join(gamesList, "\n");
	}

	// Utils::FileSystem::combine
	inline std::string combine(const std::string& folder, const std::string& name)
	{
		std::string path;
		es_path_combine(Utils::RustText::view(folder), Utils::RustText::view(name), &path, Utils::RustText::append);
		return path;
	}

	// The file that was used, among those that exist
	inline std::string loadThemedExtras(const std::string& rootPath, const std::string& stem, const std::string& crc, const std::vector<std::string>& files)
	{
		const auto exists = [&files](const std::string& path)
		{ return std::find(files.cbegin(), files.cend(), path) != files.cend(); };

		std::string path;
		if (Utils::String::endsWith(rootPath, ".xml") && exists(rootPath))
			path = rootPath;
		else
		{
			path = combine(rootPath, stem + ".xml");

			if (!exists(path) && !crc.empty())
				path = combine(rootPath, crc + ".xml");

			if (!exists(path))
				path = combine(rootPath, stem + "/theme.xml");

			if (!exists(path) && !crc.empty())
				path = combine(rootPath, crc + "/theme.xml");

			if (!exists(path))
				return "";
		}
		return path;
	}

	struct Point
	{
		float x, y;
	};

	inline std::vector<Point> initMDLabels(Point mSize, const std::vector<float>& heights)
	{
		const unsigned int colCount = 2;
		const unsigned int rowCount = (int)(heights.size() / 2);

		const Point start = { mSize.x * 0.01f, mSize.y * 0.625f };

		const float colSize = (mSize.x * 0.48f) / colCount;
		const float rowPadding = 0.01f * mSize.y;

		std::vector<Point> places;
		for (unsigned int i = 0; i < heights.size(); i++)
		{
			const unsigned int row = i % rowCount;
			Point pos = { 0.0f, 0.0f };
			if (row == 0)
				pos = { start.x + colSize * (i / rowCount), start.y + 0 };
			else
			{
				// work from the last component
				const Point lc = places[i - 1];
				pos = { lc.x + 0, lc.y + (heights[i - 1] + rowPadding) };
			}
			places.push_back(pos);
		}
		return places;
	}

	inline float valueWidth(Point mSize, float labelWidth)
	{
		const float colSize = (mSize.x * 0.48f) / 2;
		return colSize - labelWidth;
	}
}   // namespace OldGameDetails
