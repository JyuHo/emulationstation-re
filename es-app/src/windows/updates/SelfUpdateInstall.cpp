// The updates of ES on Windows: the installer of the release replaces the program once it has closed, then starts it
// again (windows/updates/UpdateInstallerHelper.cpp).
#include "windows/updates/SelfUpdateInstall.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "PathsSystem.h"
#include "es_rust_self_update.h"
#include "services/WebRequests.h"
#include "updates/UpdateChannel.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "utils/Sha256.h"
#include "utils/StringUtil.h"
#include "windows/updates/UpdateInstallerHelper.h"

#include <string>

using Utils::RustText::append;
using Utils::RustText::view;

#ifndef ES_RELEASES_URL
#define ES_RELEASES_URL "https://github.com/JyuHo/emulationstation-re/releases"
#endif

namespace
{
	const char* PLATFORM = "windows-x86_64";
	const char* UPDATE_FOLDER = "/updates";
	const char* SETUP_FILE = "update-setup.exe";

	std::string programFolder()
	{
		return Utils::FileSystem::getParent(PathsSystem::program(""));
	}

	std::string updatesFolder()
	{
		return Paths::getCachePath() + UPDATE_FOLDER;
	}

	std::string preferred(const std::string& path)
	{
		return Utils::FileSystem::getPreferredPath(path);
	}

	bool isSafePart(const std::string& text)
	{
		return es_self_update_is_safe_part(view(text));
	}

	std::string packageUrl(const selfupdate::Release& release, const selfupdate::Package& package)
	{
		// The stable channel is the latest release, whose files are under latest/download; beta uses its tag
		const std::string channel = selfupdate::channel();
		std::string url;
		es_self_update_package_url(view(ES_RELEASES_URL), view(channel), view(release.tag), view(package.file), &url, append);
		return url;
	}

	void report(const SelfUpdater::Progress& progress, const std::string& text)
	{
		if (progress)
			progress(text);
	}

	bool download(const std::string& url, const std::string& file, const std::string& label, int64_t size, const SelfUpdater::Progress& progress, std::string& error)
	{
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(file));
		Utils::FileSystem::removeFile(file);

		const std::string text = _("Downloading") + " " + label;
		const auto show = [](void* out, const uint8_t* data, size_t length) noexcept
		{
			const auto* target = static_cast<const SelfUpdater::Progress*>(out);
			if (*target)
				(*target)(std::string(reinterpret_cast<const char*>(data), length));
		};
		const EsWeb web = webRequests();
		const EsDownload what = { view(url), view(file), view(text), size };
		if (es_download(&web, &what, const_cast<SelfUpdater::Progress*>(&progress), show, &error, append))
			return true;

		LOG(LogError) << "Updates: cannot download " << url << ": " << error;
		Utils::FileSystem::removeFile(file);
		return false;
	}
}   // namespace

std::string updatePlatform()
{
	std::string platform;
	es_self_update_windows_platform(Utils::FileSystem::exists(programFolder() + "/unins000.exe"), &platform, append);
	return platform;
}

bool updateCanInstall(const std::string& platform)
{
	return es_self_update_windows_can_install(view(platform));
}

SelfUpdater::Result installUpdate(const SelfUpdater::Progress& progress)
{
	std::string error;
	const std::optional<selfupdate::Release> release = SelfUpdater::fetchLatest(&error);
	if (!release)
		return SelfUpdater::Result(error.empty() ? _("CANNOT CHECK FOR UPDATES") : error, -1);

	const auto found = release->packages.find(PLATFORM);
	if (found == release->packages.end())
		return SelfUpdater::Result(_("THIS RELEASE HAS NO PACKAGE FOR THIS SYSTEM."), -1);
	if (!isSafePart(release->tag) || !isSafePart(found->second.file))
		return SelfUpdater::Result(_("Download failed"), -1);

	const selfupdate::Package& package = found->second;
	const std::string folder = updatesFolder();
	Utils::FileSystem::createDirectory(folder);
	const std::string setup = folder + "/" + SETUP_FILE;
	std::string downloadError;
	if (!download(packageUrl(*release, package), setup, package.file, static_cast<int64_t>(package.size), progress, downloadError))
		return SelfUpdater::Result(downloadError.empty() ? _("Download failed") : _("Download failed") + ": " + downloadError, -1);

	report(progress, _("Checking") + " " + package.file);
	if (Utils::Sha256::ofFile(setup) != Utils::String::toLower(package.sha256))
	{
		Utils::FileSystem::removeFile(setup);
		LOG(LogError) << "Updates: " << package.file << " does not match its checksum";
		return SelfUpdater::Result(_("The downloaded file is corrupted"), -1);
	}

	const std::string appDir = preferred(programFolder());
	const std::string exe = preferred(PathsSystem::program(""));
	if (!startUpdateInstaller(appDir, preferred(setup), exe, folder, error))
		return SelfUpdater::Result(error, -1);

	report(progress, _("Installing") + " " + package.file);
	Utils::Platform::quitES(Utils::Platform::QuitMode::QUIT);
	return SelfUpdater::Result("", 0);
}
