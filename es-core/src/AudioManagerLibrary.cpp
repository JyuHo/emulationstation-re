// The next song of the background music: a favorite of the user, or one of the folders of music. Rust looks for the
// songs and remembers the last ones (rust/es-utils/src/music.rs).
#include "AudioManager.h"

#include "FavoriteMusicManager.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_music.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"

using Utils::RustText::view;

void AudioManager::FreeMusic::operator()(EsMusic* music) const
{
	es_music_free(music);
}

// The songs of the theme, else those of the user, else those of ES
bool AudioManager::findSongs()
{
	const EsText system = view(mSystemName);
	const bool isPerSystem = Settings::getInstance()->getBool("audio.persystem");
	const auto find = [&](const std::string& folder)
	{ return !folder.empty() && es_music_find(mSongs.get(), view(folder), isPerSystem ? &system : nullptr, Settings::UseFileCache()); };

	return find(mCurrentThemeMusicDirectory) || find(Paths::getUserMusicPath()) || find(Paths::getMusicPath());
}

void AudioManager::songStarted(const std::string& song, size_t count)
{
	playSong(song);
	es_music_remember(mSongs.get(), view(song), count);
	mPlayingSystemThemeSong = "";
}

// False without favorites: they are turned off
bool AudioManager::playFavorite(bool continueIfPlaying)
{
	const std::string file = FavoriteMusicManager::getFavoriteMusicFilePath();
	const auto favorites = FavoriteMusicManager::loadFavoriteSongs(file);
	if (favorites.empty())
	{
		LOG(LogInfo) << "No favorite music found in " << file;
		Settings::getInstance()->setBool("audio.useFavoriteMusic", false);
		Settings::getInstance()->saveFile();
		return false;
	}

	if (mCurrentMusic && continueIfPlaying)
		return true;

	const auto& [song, name] = favorites[Randomizer::random(static_cast<int>(favorites.size()))];
	LOG(LogInfo) << "Playing favorite music: " << name << " (" << song << ")";
	playMusic(song);
	songStarted(song, favorites.size());
	return true;
}

void AudioManager::playRandomMusic(bool continueIfPlaying)
{
	if (!Settings::BackgroundMusic())
		return;

	if (Settings::getInstance()->getBool("audio.useFavoriteMusic") && playFavorite(continueIfPlaying))
		return;

	if ((mCurrentMusic && continueIfPlaying) || !findSongs())
		return;

	const auto random = [](int32_t count) noexcept -> int32_t
	{ return Randomizer::random(count); };

	std::string song;
	do
	{
		song.clear();
		es_music_choose(mSongs.get(), random, &song, Utils::RustText::append);
		playMusic(song);
	} while (mInitialized && !mCurrentMusic && es_music_drop(mSongs.get(), view(song)));   // it cannot be played: another one

	songStarted(song, 0);
}
