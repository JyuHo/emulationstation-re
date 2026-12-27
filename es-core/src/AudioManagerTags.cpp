#include "AudioManager.h"

#include "es_rust.h"
#include "utils/RustText.h"

// Tells the title of a song that starts, from its tags or else from the name of its file (rust/es-utils/src/song.rs).
void AudioManager::playSong(const std::string& song)
{
	if (song == mCurrentSong)
		return;

	if (song.empty())
	{
		mSongNameChanged = true;
		mCurrentSong = "";
		return;
	}

	std::string title;
	es_song_title(Utils::RustText::view(song), &title, Utils::RustText::append);
	setSongName(title);
}
