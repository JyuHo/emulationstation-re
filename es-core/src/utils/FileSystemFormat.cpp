#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "Paths.h"

#include <sys/stat.h>
#include <string.h>
#include <algorithm>
#include <set>
#include <thread>
#include <dirent.h>
#include <unistd.h>
#include <mutex>
#include <fstream>
#include <sstream>
#include <optional>
#include <climits>

namespace Utils
{
	namespace FileSystem
	{

		std::string megaBytesToString(unsigned long size)
		{
			static const char* SIZES[] = { "MB", "GB", "TB" };
			int div = 0;
			unsigned long rem = 0;

			while (size >= 1024 && div < (int)(sizeof SIZES / sizeof *SIZES))
			{
				rem = (size % 1024);
				div++;
				size /= 1024;
			}

			double size_d = (float)size + (float)rem / 1024.0;

			std::ostringstream out;
			out.precision(2);
			out << std::fixed << size_d << " " << SIZES[div];
			return out.str();
		}

		std::string kiloBytesToString(unsigned long size)
		{
			static const char* SIZES[] = { "KB", "MB", "GB", "TB" };
			int div = 0;
			unsigned long rem = 0;

			while (size >= 1024 && div < (int)(sizeof SIZES / sizeof *SIZES))
			{
				rem = (size % 1024);
				div++;
				size /= 1024;
			}

			double size_d = (float)size + (float)rem / 1024.0;

			std::ostringstream out;
			out.precision(2);
			out << std::fixed << size_d << " " << SIZES[div];
			return out.str();
		}

		std::string getTempPath()
		{
			static std::string path;

			if (path.empty())
			{
				path = Utils::FileSystem::getGenericPath(Paths::getCachePath() + "/tmp");
			}

			if (!Utils::FileSystem::isDirectory(path))
				Utils::FileSystem::createDirectory(path);

			return path;
		}

		std::string getPdfTempPath()
		{
			static std::string pdfpath;

			if (pdfpath.empty())
			{
				pdfpath = Utils::FileSystem::getGenericPath(Paths::getCachePath() + "/pdftmp");
			}

			if (!Utils::FileSystem::isDirectory(pdfpath))
				Utils::FileSystem::createDirectory(pdfpath);

			return pdfpath;
		}

	}   // namespace FileSystem
}   // namespace Utils
