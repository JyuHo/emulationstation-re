// Desktop audio of the control center: the panel prefers the system mixer (PipeWire, PulseAudio or
// ALSA) over ES's own, since the game owns the audio device while it runs. The backend is detected
// from the volume it reports, and the commands are fixed except for the volume number.
#include "ControlCenterInternal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace ControlCenterDetail
{
	std::string capture(const std::string& command)
	{
		std::string result;
		FILE* pipe = popen(command.c_str(), "r");   // NOLINT(bugprone-command-processor): fixed commands, only the volume number is added
		if (pipe == nullptr)
			return result;

		char buffer[256];
		while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
			result += buffer;

		pclose(pipe);
		return result;
	}

	AudioBackend detectAudioBackend()
	{
		if (capture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null").find("Volume:") != std::string::npos)
			return AudioBackend::Wpctl;
		if (capture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Pactl;
		if (capture("amixer get Master 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Amixer;

		return AudioBackend::None;
	}

	int percentIn(const std::string& text)
	{
		const size_t percent = text.find('%');
		if (percent == std::string::npos)
			return 0;

		size_t start = percent;
		while (start > 0 && std::isdigit(static_cast<unsigned char>(text[start - 1])))
			--start;

		return start < percent ? static_cast<int>(std::strtol(text.substr(start, percent - start).c_str(), nullptr, 10)) : 0;
	}

	int systemVolume(AudioBackend backend)
	{
		if (backend == AudioBackend::Wpctl)
		{
			const std::string text = capture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null");
			const size_t value = text.find("Volume:");
			if (value != std::string::npos)
				return static_cast<int>(std::lround(std::strtof(text.c_str() + value + 7, nullptr) * 100.0f));

			return 0;
		}

		if (backend == AudioBackend::Pactl)
			return percentIn(capture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null"));

		if (backend == AudioBackend::Amixer)
			return percentIn(capture("amixer get Master 2>/dev/null"));

		return 0;
	}

	void setSystemVolume(AudioBackend backend, int volume)
	{
		volume = std::clamp(volume, 0, 100);
		const std::string percent = std::to_string(volume) + "%";

		switch (backend)
		{
		case AudioBackend::Wpctl:
			capture("wpctl set-volume @DEFAULT_AUDIO_SINK@ " + percent + " 2>/dev/null");
			break;
		case AudioBackend::Pactl:
			capture("pactl set-sink-volume @DEFAULT_SINK@ " + percent + " 2>/dev/null");
			break;
		case AudioBackend::Amixer:
			capture("amixer sset Master " + percent + " 2>/dev/null");
			break;
		default:
			break;
		}
	}
}   // namespace ControlCenterDetail
