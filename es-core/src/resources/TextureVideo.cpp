#include "resources/TextureHost.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <vlc/vlc.h>

#include <iterator>
#include <memory>

using Utils::RustText::text;

namespace
{
	const int PLACE = 1500;   // of the picture in the video, in milliseconds

	void savePicture(libvlc_media_player_t* player, const std::string& to)
	{
		libvlc_media_player_set_rate(player, 1);
		libvlc_audio_set_mute(player, 1);
		libvlc_media_player_play(player);
		libvlc_media_player_set_time(player, PLACE);

		auto time = libvlc_media_player_get_time(player);
		for (int i = 0; time <= PLACE && i < 100; ++i)   // avoid infinite loop
			time = libvlc_media_player_get_time(player);

		libvlc_video_take_snapshot(player, 0, to.c_str(), 0, 0);
		libvlc_media_player_stop(player);
	}
}   // namespace

bool TextureHost::saveVideoPicture(EsText video, EsText to) noexcept
{
	static const char* const ARGUMENTS[] = { "--quiet", "--rate=1", "--video-filter=scene", "--intf=dummy", "--vout=dummy",
		"--scene-format=jpeg", "--scene-ratio=1", "--no-video-title-show" };

	const std::unique_ptr<libvlc_instance_t, decltype(&libvlc_release)> vlc(libvlc_new(std::size(ARGUMENTS), ARGUMENTS), libvlc_release);
	if (!vlc)
		return false;

	const std::string path = Utils::FileSystem::getPreferredPath(text(video));
	const std::unique_ptr<libvlc_media_t, decltype(&libvlc_media_release)> media(libvlc_media_new_path(vlc.get(), path.c_str()), libvlc_media_release);
	if (!media)
		return false;

	libvlc_media_add_option(media.get(), ":no-audio");
	libvlc_media_add_option(media.get(), ":start-time=1.5");

	const std::unique_ptr<libvlc_media_player_t, decltype(&libvlc_media_player_release)> player(libvlc_media_player_new_from_media(media.get()), libvlc_media_player_release);
	if (!player)
		return false;

	savePicture(player.get(), text(to));
	return true;
}
