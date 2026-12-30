#include "AnimatedGifPlaylist.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

AnimatedGifPlaylist::AnimatedGifPlaylist(const std::string& fileName, int totalFrames, int delay)
    : mState(es_gif_playlist_new(view(fileName), totalFrames, delay))
{
}

AnimatedGifPlaylist::~AnimatedGifPlaylist()
{
	es_gif_playlist_free(mState);
}

std::string AnimatedGifPlaylist::getNextItem()
{
	std::string result;
	es_gif_playlist_next(mState, &result, append);
	return result;
}

int AnimatedGifPlaylist::getDelay()
{
	return es_gif_playlist_delay(mState);
}

bool AnimatedGifPlaylist::getRotateOnShow()
{
	return false;
}
