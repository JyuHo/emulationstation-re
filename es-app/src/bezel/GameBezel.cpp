// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "bezel/GameBezel.h"

#include "Log.h"
#include "Paths.h"
#include "bezel/X11BezelOverlay.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
	bool hasWaylandDisplay()
	{
		const char* wayland = std::getenv("WAYLAND_DISPLAY");
		const char* gamescope = std::getenv("GAMESCOPE_WAYLAND_DISPLAY");
		return (wayland != nullptr && *wayland != '\0') || (gamescope != nullptr && *gamescope != '\0');
	}
}   // namespace

GameBezel::GameBezel(std::filesystem::path image)
    : mImage(std::move(image)), mStart(std::chrono::steady_clock::now())
{
}

GameBezel::~GameBezel()
{
	stopHelper();
}

bool GameBezel::isEnabled()
{
	const char* value = std::getenv("ES_RE_STANDALONE_BEZEL");
	if (value == nullptr || *value == '\0')
		value = std::getenv("ES_RE_X11_BEZEL");

	if (value != nullptr && *value != '\0')
		return std::strcmp(value, "0") != 0;

	// On a graphical session the backend is on by default; KMS/DRM builds without
	// Wayland or X11 keep the old full-screen behavior.
	const char* display = std::getenv("DISPLAY");
	return hasWaylandDisplay() || (display != nullptr && *display != '\0');
}

std::string GameBezel::helperPath() const
{
	if (const char* value = std::getenv("ES_BEZEL_OVERLAY"); value != nullptr && *value != '\0')
		return value;

	std::string local = Paths::getEmulationStationPath() + "/es-bezel-overlay";
	if (access(local.c_str(), X_OK) == 0)
		return local;

	return "es-bezel-overlay";   // looked up in PATH by execlp
}

bool GameBezel::spawnHelper()
{
	const std::string helper = helperPath();
	const std::string log = Paths::getLogPath() + "/bezel-overlay.log";

	const pid_t pid = fork();
	if (pid < 0)
	{
		LOG(LogWarning) << "GameBezel: cannot start the Wayland overlay: " << std::strerror(errno);
		return false;
	}

	if (pid == 0)
	{
		// Do not leave the overlay behind if ES is killed.
		prctl(PR_SET_PDEATHSIG, SIGTERM);
		if (getppid() == 1)
			_exit(0);

		const int fd = open(log.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
		if (fd >= 0)
		{
			dup2(fd, STDOUT_FILENO);
			dup2(fd, STDERR_FILENO);
			close(fd);
		}

		if (helper.find('/') == std::string::npos)
			execlp(helper.c_str(), helper.c_str(), mImage.c_str(), static_cast<char*>(nullptr));
		else
			execl(helper.c_str(), helper.c_str(), mImage.c_str(), static_cast<char*>(nullptr));

		_exit(127);
	}

	mHelperPid = static_cast<int>(pid);
	return true;
}

void GameBezel::stopHelper()
{
	if (mHelperPid <= 0)
		return;

	kill(mHelperPid, SIGTERM);
	waitpid(mHelperPid, nullptr, 0);
	mHelperPid = -1;
}

void GameBezel::fallBackToX11()
{
	stopHelper();
	mBackend = Backend::None;

	if (const char* display = std::getenv("DISPLAY"); display != nullptr && *display != '\0')
	{
		mOverlay = X11BezelOverlay::create(mImage);
		if (mOverlay != nullptr)
		{
			mBackend = Backend::X11;
			mOverlay->setVisible(mVisible);
		}
	}
}

void GameBezel::tick()
{
	if (mTried && mBackend == Backend::Wayland && mHelperPid > 0)
	{
		int status = 0;
		if (waitpid(mHelperPid, &status, WNOHANG) == mHelperPid)
		{
			mHelperPid = -1;
			LOG(LogWarning) << "GameBezel: Wayland overlay exited, falling back to X11";
			fallBackToX11();
		}
		return;
	}

	if (mTried || std::chrono::steady_clock::now() - mStart < std::chrono::milliseconds(750))
		return;

	mTried = true;

#ifdef ES_HAVE_WAYLAND_BEZEL
	if (hasWaylandDisplay())
	{
		if (spawnHelper())
		{
			mBackend = Backend::Wayland;
			if (mOverlay != nullptr)
				mOverlay->setVisible(false);
			if (!mVisible)
				stopHelper();
			LOG(LogInfo) << "GameBezel: Wayland overlay " << mImage;
			return;
		}
	}
#endif

	fallBackToX11();
	if (mBackend == Backend::X11)
		LOG(LogInfo) << "GameBezel: X11 overlay " << mImage;
	else
		LOG(LogWarning) << "GameBezel: no external bezel for " << mImage;
}

void GameBezel::setVisible(bool visible)
{
	mVisible = visible;

	if (mOverlay != nullptr)
		mOverlay->setVisible(visible);

	if (mBackend != Backend::Wayland)
		return;

	if (!visible)
		stopHelper();
	else if (mTried && mHelperPid <= 0 && !spawnHelper())
		fallBackToX11();
}
