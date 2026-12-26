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

		// File contents and text helpers. readAll* strips a UTF-8 BOM and returns
		// an empty result on unreadable files; writeAllText creates the file with
		// the default permissions. combine() joins path fragments while collapsing
		// duplicate separators.
		std::string combine(const std::string& _path, const std::string& filename)
		{
			std::string gp = getGenericPath(_path);

			if (Utils::String::startsWith(filename, "/.."))
			{
				auto f = getPathList(filename);

				int count = 0;
				for (auto it = f.cbegin(); it != f.cend(); ++it)
				{
					if (*it != "..")
						break;

					count++;
				}

				if (count > 0)
				{
					auto list = getPathList(gp);

					std::string result;

					for (int i = 0; i < (int)list.size() - count; i++)
					{
						if (result.empty())
							result = list.at(i);
						else
							result = result + "/" + list.at(i);   // NOLINT
					}

					std::vector<std::string> fn(f.begin(), f.end());
					for (int i = count; i < (int)fn.size(); i++)
					{
						if (result.empty())
							result = fn.at(i);
						else
							result = result + "/" + fn.at(i);   // NOLINT
					}

					return result;
				}
			}

			if (gp.empty())
				return filename;
			else if (Utils::String::endsWith(gp, ":/"))
				return gp + filename;
			else if (Utils::String::endsWith(gp, ":"))
				return gp + "/" + filename;

			if (!Utils::String::endsWith(gp, "/") && !Utils::String::endsWith(gp, "\\"))
				if (!Utils::String::startsWith(filename, "/") && !Utils::String::startsWith(filename, "\\"))
					gp += "/";   // NOLINT

			return gp + filename;
		}

		unsigned long long getFileSize(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			struct stat64 info;

			// check if stat64 succeeded
			if ((stat64(path.c_str(), &info) == 0))
				return (unsigned long long)info.st_size;

			return 0;
		}

		Utils::Time::DateTime getFileCreationDate(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			struct stat64 info;

			// check if stat64 succeeded
			if ((stat64(path.c_str(), &info) == 0))
				return Utils::Time::DateTime(info.st_ctime);
			return Utils::Time::DateTime();
		}

		Utils::Time::DateTime getFileModificationDate(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			struct stat64 info;

			// check if stat64 succeeded
			if ((stat64(path.c_str(), &info) == 0))
				return Utils::Time::DateTime(info.st_mtime);
			return Utils::Time::DateTime();
		}

		static void skipUtf8Bom(std::ifstream& file)
		{
			if (!file.is_open())
				return;

			char bom[3];
			if (file.read(bom, 3) && bom[0] == '\xEF' && bom[1] == '\xBB' && bom[2] == '\xBF')
				return;

			file.clear();   // a file of one or two bytes is over
			file.seekg(0);
		}

		std::vector<char> readAllBytes(const std::string& fileName)
		{
			std::ifstream file(WINSTRINGW(fileName), std::ios::binary | std::ios::ate);
			if (!file.is_open())
				return {};

			std::streampos size = file.tellg();
			if (size <= 0 || size == LLONG_MAX)
				return {};

			file.seekg(0, std::ios::beg);

			std::vector<char> buffer(size);
			if (!file.read(buffer.data(), size))
				return {};

			return buffer;
		}

		std::list<std::string> readAllLines(const std::string& fileName)
		{
			std::list<std::string> lines;

			std::ifstream file(WINSTRINGW(fileName));
			if (!file.is_open())
				return lines;

			skipUtf8Bom(file);

			std::string line;
			while (std::getline(file, line))
				lines.push_back(line);

			file.close();
			return lines;
		}

		std::string readAllText(const std::string& fileName)
		{
			std::ifstream t(WINSTRINGW(fileName));

			skipUtf8Bom(t);

			std::stringstream buffer;
			buffer << t.rdbuf();
			return buffer.str();
		}

		void writeAllText(const std::string& fileName, const std::string& text)
		{
			FILE* file = fopen(fileName.c_str(), "wb");
			if (file == nullptr)
				return;

			void* buffer = (void*)text.data();
			size_t size = text.size();

			fwrite(buffer, 1, size, file);
			fclose(file);

			FileCache::remove(getGenericPath(fileName));
		}

	}   // namespace FileSystem
}   // namespace Utils
