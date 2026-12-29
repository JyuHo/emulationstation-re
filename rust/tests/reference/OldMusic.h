#pragma once
#ifndef ES_REFERENCE_OLD_MUSIC_H
#define ES_REFERENCE_OLD_MUSIC_H

// The C++ code of AudioManager.cpp and AudioManagerLibrary.cpp that es-utils/src/music.rs replaced. The settings, the
// random numbers and the songs that the mixer refuses come from the test.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace OldMusic
{
	constexpr int MAX_VOLUME = 128;

	inline int getMaxMusicVolume(int linearVolume)
	{
		double logarithmicVolume = (linearVolume == 0) ? 0 : std::pow(10.0, (linearVolume - 100) / 40.0) * MAX_VOLUME;
		int ret = static_cast<int>(logarithmicVolume);
		if (ret > MAX_VOLUME)
			return MAX_VOLUME;

		if (ret < 0)
			return 0;

		return ret;
	}

	// True if the mixer received the volume
	inline bool update(float& mMusicVolume, int maxVol, bool mVideoPlaying, int deltaTime)
	{
		float deltaVol = deltaTime / 8.0f;

		int minVol = maxVol / 20;
		if (maxVol > 0 && minVol == 0)
			minVol = 1;

		if (mVideoPlaying && mMusicVolume != minVol)
		{
			if (mMusicVolume > minVol)
			{
				mMusicVolume -= deltaVol;
				if (mMusicVolume < minVol)
					mMusicVolume = minVol;
			}

			return true;
		}
		else if (!mVideoPlaying && mMusicVolume != maxVol)
		{
			if (mMusicVolume < maxVol)
			{
				mMusicVolume += deltaVol;
				if (mMusicVolume > maxVol)
					mMusicVolume = maxVol;
			}
			else
				mMusicVolume = maxVol;

			return true;
		}
		return false;
	}

	struct Item
	{
		std::string path;
		bool isFolder;
	};

	inline std::vector<Item> getDirContent(const std::string& path)
	{
		std::vector<Item> items;
		es_disk_list(Utils::RustText::view(path), false, &items, [](void* out, EsText item, bool isFolder, bool isHidden)
		    {
			if (!isHidden)
				static_cast<std::vector<Item>*>(out)->push_back({ Utils::RustText::text(item), isFolder }); });
		return items;
	}

	struct Player
	{
		bool perSystem = false;
		std::string mSystemName;
		std::deque<std::string> mLastPlayed;
		std::set<std::string> refused;
		std::function<int(int)> random;

		void getMusicIn(const std::string& path, std::vector<std::string>& all_matching_files)
		{
			bool anySystem = !perSystem;

			for (const auto& item : getDirContent(path))
			{
				if (item.isFolder)
				{
					if (item.path == "." || item.path == "..")
						continue;

					if (anySystem || mSystemName == item.path.substr(item.path.rfind('/') + 1))
						getMusicIn(item.path, all_matching_files);
				}
				else if (es_path_media(Utils::RustText::view(item.path)) == ES_MEDIA_AUDIO)
					all_matching_files.push_back(item.path);
			}
		}

		void addLastPlayed(const std::string& newSong, int totalMusic)
		{
			int historySize = std::floor(totalMusic * 0.4);
			if (historySize < 1)
				return;

			while ((int)mLastPlayed.size() > historySize)
				mLastPlayed.pop_back();

			mLastPlayed.push_front(newSong);
		}

		bool songWasPlayedRecently(const std::string& song)
		{
			return std::find(mLastPlayed.begin(), mLastPlayed.end(), song) != mLastPlayed.end();
		}

		// The song that plays, or the last one that could not
		std::string playRandomMusic(const std::string& folder)
		{
			std::vector<std::string> musics;
			getMusicIn(folder, musics);
			if (musics.empty())
				return "";
		retry:
			int randomIndex = random(musics.size());

			int maxRecent = musics.size() - 1;
			while (maxRecent > 0 && songWasPlayedRecently(musics[randomIndex]))
			{
				randomIndex = random(musics.size());
				maxRecent--;
			}

			std::string path = musics[randomIndex];
			if (refused.contains(path) && musics.size() > 1)
			{
				musics.erase(std::remove(musics.begin(), musics.end(), path), musics.end());
				goto retry;
			}

			addLastPlayed(path, musics.size());
			return path;
		}
	};
}   // namespace OldMusic

#endif   // ES_REFERENCE_OLD_MUSIC_H
