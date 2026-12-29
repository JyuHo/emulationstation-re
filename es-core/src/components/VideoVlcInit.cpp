#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "Log.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>
#include <mutex>

VideoContext* VideoVlcComponent::createContext()
{
	// Create an RGBA surface to render the video into
	VideoContext* ctx = new VideoContext();
	ctx->surfaces[0] = new unsigned char[mVideoWidth * mVideoHeight * 4];
	ctx->surfaces[1] = new unsigned char[mVideoWidth * mVideoHeight * 4];
	ctx->hasFrame[0] = false;
	ctx->hasFrame[1] = false;

	resize();

	return ctx;
}

void VideoVlcComponent::init()
{
	// a theme can need it while the start of ES still loads it in another thread
	static std::mutex mutex;
	const std::lock_guard lock(mutex);
	if (mVLC != nullptr)
		return;

	std::vector<std::string> cmdline;
	cmdline.push_back("--quiet");
	cmdline.push_back("--no-video-title-show");

	std::string commandLine = SystemConf::getInstance()->get("vlc.commandline");
	if (!commandLine.empty())
	{
		std::vector<std::string> tokens = Utils::String::split(commandLine, ' ');
		for (const auto& token : tokens)
			cmdline.push_back(token);
	}

	const char** theArgs = new const char*[cmdline.size()];

	for (int i = 0; i < (int)cmdline.size(); i++)
		theArgs[i] = cmdline[i].c_str();

	mVLC = libvlc_new(cmdline.size(), theArgs);

	delete[] theArgs;

	if (mVLC == nullptr)
	{
		const char* error = libvlc_errmsg();
		const char* pluginPath = std::getenv("VLC_PLUGIN_PATH");
		LOG(LogError) << "VideoVlc: libvlc_new failed"
		              << (error != nullptr ? std::string(": ") + error : std::string())
		              << " (VLC_PLUGIN_PATH=" << (pluginPath != nullptr ? pluginPath : "<unset>") << ")";
	}
	else
	{
		const char* pluginPath = std::getenv("VLC_PLUGIN_PATH");
		LOG(LogInfo) << "VideoVlc: libVLC " << libvlc_get_version()
		             << " (VLC_PLUGIN_PATH=" << (pluginPath != nullptr ? pluginPath : "<unset>") << ")";
	}
}
