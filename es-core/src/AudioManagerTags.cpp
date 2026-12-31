#include "AudioManager.h"

#include "es_rust_core_audio.h"
#include "es_rust_music.h"
#include "utils/RustText.h"

// Tells the title of a song that starts, from its tags or else from the name of its file, and remembers it
// (rust/es-utils/src/song.rs and core_audio.rs).
void AudioManager::songStarted(const std::string& song, size_t count)
{
	es_audio_song_started(mState, mSongs.get(), Utils::RustText::view(song), count);
}
