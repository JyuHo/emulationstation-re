#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"
#include "utils/RustText.h"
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

		static std::string sizeToString(unsigned long size, size_t unit)
		{
			std::string text;
			es_size_text(size, unit, &text, RustText::append);
			return text;
		}

		std::string megaBytesToString(unsigned long size)
		{
			return sizeToString(size, 1);
		}

		std::string kiloBytesToString(unsigned long size)
		{
			return sizeToString(size, 0);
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
