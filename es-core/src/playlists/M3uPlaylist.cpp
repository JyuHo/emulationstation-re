#include "M3uPlaylist.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

M3uPlaylist::M3uPlaylist(const std::string& fileName)
    : mState(es_m3u_playlist_new(view(fileName)))
{
}

M3uPlaylist::~M3uPlaylist()
{
	es_m3u_playlist_free(mState);
}

std::string M3uPlaylist::getNextItem()
{
	std::string result;
	es_m3u_playlist_next(mState, &result, append);
	return result;
}

int M3uPlaylist::getDelay()
{
	return es_m3u_playlist_delay(mState);
}

bool M3uPlaylist::getRotateOnShow()
{
	return es_m3u_playlist_rotate_on_show(mState);
}
