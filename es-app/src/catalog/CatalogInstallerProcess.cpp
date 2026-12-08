#include "catalog/CatalogInstallerUtils.h"

#include "Log.h"
#include "Paths.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstdlib>

#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace CatalogInstallerUtils
{
	std::string downloadsPath()
	{
		return Paths::getCachePath() + "/catalog";
	}

	// Runs a program without a shell, so that nothing in the catalog is ever
	// interpreted as shell syntax. Each line it prints goes to onLine. Returns
	// its exit code, or -1 when it could not be started.
	int run(const std::vector<std::string>& argv, const std::function<void(const std::string&)>& onLine)
	{
		LOG(LogInfo) << "Catalog: running " << Utils::String::join(argv, " ");

		int fds[2];
		if (pipe(fds) != 0)
			return -1;

		pid_t pid = fork();
		if (pid < 0)
		{
			close(fds[0]);
			close(fds[1]);
			return -1;
		}

		if (pid == 0)
		{
			dup2(fds[1], STDOUT_FILENO);
			dup2(fds[1], STDERR_FILENO);
			close(fds[0]);
			close(fds[1]);

			std::vector<char*> args;
			args.reserve(argv.size());
			for (auto& a : argv)
				args.push_back(const_cast<char*>(a.c_str()));
			args.push_back(nullptr);

			execvp(args[0], args.data());
			_exit(127);
		}

		close(fds[1]);

		std::string pending;
		char buffer[512];
		ssize_t n;
		while ((n = read(fds[0], buffer, sizeof(buffer))) > 0)
		{
			pending.append(buffer, n);

			size_t eol;
			while ((eol = pending.find_first_of("\r\n")) != std::string::npos)
			{
				auto line = Utils::String::trim(pending.substr(0, eol));
				pending.erase(0, eol + 1);
				if (!line.empty())
				{
					LOG(LogDebug) << "Catalog: " << line;
					if (onLine)
						onLine(line);
				}
			}
		}
		close(fds[0]);

		int status = 0;
		if (waitpid(pid, &status, 0) < 0)
			return -1;

		return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
	}

	bool findInPath(const std::string& binary)
	{
		const char* path = std::getenv("PATH");
		if (path == nullptr)
			return false;

		for (const auto& dir : Utils::String::split(path, ':'))
		{
			if (dir.empty())
				continue;

			std::string candidate = dir;
			candidate += '/';
			candidate += binary;
			if (access(candidate.c_str(), X_OK) == 0)
				return true;
		}

		return false;
	}

	std::string userFlatpakPath()
	{
		const char* dataHome = std::getenv("XDG_DATA_HOME");
		if (dataHome && *dataHome)
			return std::string(dataHome) + "/flatpak";

		return Paths::getHomePath() + "/.local/share/flatpak";
	}

	bool isFlatpakInstalled(const std::string& ref)
	{
		return fs::exists(userFlatpakPath() + "/app/" + ref) || fs::exists("/var/lib/flatpak/app/" + ref);
	}

	bool makeExecutable(const fs::path& file)
	{
		std::error_code ec;
		fs::permissions(file, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
		return !ec;
	}

	std::string fileNameOf(const std::string& url)
	{
		auto name = Utils::FileSystem::getFileName(url);
		auto query = name.find('?');
		if (query != std::string::npos)
			name = name.substr(0, query);
		return name;
	}

	catalog::SystemConfigPaths systemConfigPaths()
	{
		catalog::SystemConfigPaths paths;
		paths.configDir = Paths::getConfigPath();
		paths.baseConfigPath = SystemData::getConfigPath();
		paths.homePath = Paths::getHomePath();
		paths.roots = { Paths::getConfigPath(), Paths::getEmulationStationPath() };
		paths.roots.insert(paths.roots.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
		paths.roots.insert(paths.roots.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());
		return paths;
	}
}   // namespace CatalogInstallerUtils
