// The next song of the background music: a favorite of the user, or one of the folders of music. Rust looks for the
// songs and remembers the last ones (rust/es-utils/src/music.rs and core_audio.rs).
#include "AudioManager.h"

#include "FavoriteMusicManager.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_core_audio.h"
#include "es_rust_music.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

void AudioManager::FreeMusic::operator()(EsMusic* music) const
{
	es_music_free(music);
}

// The songs of the theme, else those of the user, else those of ES
bool AudioManager::findSongs()
{
	const std::string userMusicPath = Paths::getUserMusicPath();
	const std::string esMusicPath = Paths::getMusicPath();
	return es_audio_find_songs(mState, mSongs.get(), view(userMusicPath), view(esMusicPath),
	    Settings::getInstance()->getBool("audio.persystem"), Settings::UseFileCache());
}

// False without favorites: they are turned off
bool AudioManager::playFavorite(bool continueIfPlaying)
{
	const std::string file = FavoriteMusicManager::getFavoriteMusicFilePath();
	const auto favorites = FavoriteMusicManager::loadFavoriteSongs(file);
	const auto random = [](int32_t count) noexcept -> int32_t
	{ return Randomizer::random(count); };
	const EsFavoriteChoice choice = es_audio_favorite_action(mState, favorites.size(), continueIfPlaying, random);
	if (choice.action == 0)
	{
		LOG(LogInfo) << "No favorite music found in " << file;
		Settings::getInstance()->setBool("audio.useFavoriteMusic", false);
		Settings::getInstance()->saveFile();
		return false;
	}
	if (choice.action == 1)
		return true;

	const auto& [song, name] = favorites[choice.index];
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

	if (!es_audio_random_allowed(mState, continueIfPlaying) || !findSongs())
		return;

	const auto random = [](int32_t count) noexcept -> int32_t
	{ return Randomizer::random(count); };

	std::string song;
	do
	{
		song.clear();
		es_music_choose(mSongs.get(), random, &song, append);
		playMusic(song);
	} while (es_audio_random_retry(mState) && es_music_drop(mSongs.get(), view(song)));   // it cannot be played: another one

	songStarted(song, 0);
}
