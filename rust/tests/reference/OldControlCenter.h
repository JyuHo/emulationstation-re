#pragma once
#ifndef ES_REFERENCE_OLD_CONTROL_CENTER_H
#define ES_REFERENCE_OLD_CONTROL_CENTER_H

// The C++ code of ControlCenterAudio, ControlCenterProcess, ControlCenterFile and ControlCenterCapture that
// es-utils/src/desktop_sound.rs and screenshot.rs replaced. The screen is always 1920x1080.

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace OldControlCenter
{
	enum class AudioBackend
	{
		None,
		Wpctl,
		Pactl,
		Amixer
	};

	inline std::string capture(const std::string& command)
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

	inline AudioBackend detectAudioBackend()
	{
		if (capture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null").find("Volume:") != std::string::npos)
			return AudioBackend::Wpctl;
		if (capture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Pactl;
		if (capture("amixer get Master 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Amixer;

		return AudioBackend::None;
	}

	inline int percentIn(const std::string& text)
	{
		const size_t percent = text.find('%');
		if (percent == std::string::npos)
			return 0;

		size_t start = percent;
		while (start > 0 && std::isdigit(static_cast<unsigned char>(text[start - 1])))
			--start;

		return start < percent ? static_cast<int>(std::strtol(text.substr(start, percent - start).c_str(), nullptr, 10)) : 0;
	}

	inline int systemVolume(AudioBackend backend)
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

	inline void setSystemVolume(AudioBackend backend, int volume)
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
	inline bool commandExists(const char* command)
	{
		const char* path = std::getenv("PATH");
		if (path == nullptr)
			return false;

		const std::string dirs(path);
		size_t start = 0;
		while (start <= dirs.size())
		{
			const size_t end = dirs.find(':', start);
			std::string dir = dirs.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (dir.empty())
				dir = ".";

			if (access((dir + "/" + command).c_str(), X_OK) == 0)
				return true;

			if (end == std::string::npos)
				break;

			start = end + 1;
		}

		return false;
	}

	// A program is started directly, with its arguments as separate entries: a path or a display
	// name with spaces can never be reinterpreted by a shell.
	inline bool runProcess(const std::vector<std::string>& args)
	{
		if (args.empty())
			return false;

		std::vector<char*> argv;
		argv.reserve(args.size() + 1);
		for (const std::string& arg : args)
			argv.push_back(const_cast<char*>(arg.c_str()));
		argv.push_back(nullptr);

		pid_t pid = 0;
		if (posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) != 0)
			return false;

		int status = 0;
		while (waitpid(pid, &status, 0) < 0)
		{
			if (errno != EINTR)
				return false;
		}

		return WIFEXITED(status) && WEXITSTATUS(status) == 0;
	}

	inline bool waitForFile(const std::string& path, int milliseconds)
	{
		for (int waited = 0; waited < milliseconds; waited += 100)
		{
			if (std::filesystem::exists(path))
				return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		return std::filesystem::exists(path);
	}

	inline bool captureScreen(const std::string& path, bool isWayland)
	{
		unlink(path.c_str());

		if (isWayland && commandExists("grim"))
		{
			if (runProcess({ "grim", path }) && waitForFile(path, 1000))
				return true;
		}

		if (commandExists("spectacle"))
		{
			if (runProcess({ "spectacle", "-b", "-n", "-f", "-o", path }) && waitForFile(path, 2000))
				return true;
		}

		const char* display = std::getenv("DISPLAY");
		if (display != nullptr && *display != '\0' && commandExists("ffmpeg"))
		{
			const int width = 1920;
			const int height = 1080;

			const std::string size = std::to_string(width) + "x" + std::to_string(height);
			if (runProcess({ "ffmpeg", "-loglevel", "error", "-f", "x11grab", "-video_size", size,
			        "-i", display, "-frames:v", "1", "-y", path }) &&
			    waitForFile(path, 2000))
				return true;
		}

		if (commandExists("import"))
		{
			if (runProcess({ "import", "-window", "root", path }) && waitForFile(path, 2000))
				return true;
		}

		if (commandExists("scrot"))
		{
			if (runProcess({ "scrot", path }) && waitForFile(path, 1000))
				return true;
		}

		return false;
	}
}   // namespace OldControlCenter

#endif   // ES_REFERENCE_OLD_CONTROL_CENTER_H
