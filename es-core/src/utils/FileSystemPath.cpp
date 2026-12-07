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

		std::string getCWDPath()
		{
			// return current working directory path
			char temp[2048];
			return (getcwd(temp, 2048) ? getGenericPath(temp) : "");
		}

		std::string getPreferredPath(const std::string& _path)
		{
			return _path;
		}

		std::string getGenericPath(const std::string& _path)
		{
			if (_path.empty())
				return _path;

			if (_path.find('\\') == std::string::npos && _path.find("//") == std::string::npos && _path.back() != '/')
				return _path;

			std::string path = _path;
			size_t offset = std::string::npos;

			// remove "\\\\?\\"
			if (path[0] == '\\' && (path.find("\\\\?\\")) == 0)
				path.erase(0, 4);

			// convert '\\' to '/'
			while ((offset = path.find('\\')) != std::string::npos)
				path[offset] = '/';   // .replace(offset, 1, "/");

			// remove double '/'
			while ((offset = path.find("//")) != std::string::npos)
				path.erase(offset, 1);

			// remove trailing '/'
			while (path.length() && ((offset = path.find_last_of('/')) == (path.length() - 1)))
				path.erase(offset, 1);

			// return generic path
			return path;
		}

		std::string getEscapedPath(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// insert a backslash before most characters that would mess up a bash path
			const char* invalidChars = "\\ '\"!$^&*(){}[]?;<>";
			const char* invalidChar = invalidChars;

			while (*invalidChar)
			{
				size_t start = 0;
				size_t offset = 0;

				while ((offset = path.find(*invalidChar, start)) != std::string::npos)
				{
					start = offset + 1;

					if ((offset == 0) || (path[offset - 1] != '\\'))
					{
						path.insert(offset, 1, '\\');
						++start;
					}
				}

				++invalidChar;
			}

			// return escaped path
			return path;
		}

		std::string getCanonicalPath(const std::string& _path)
		{
			// temporary hack for builtin resources
			if (_path.size() >= 2 && _path[0] == ':' && _path[1] == '/')
				return _path;

			// For absolute paths, skip the stat — exists() is only needed to resolve
			// relative paths, and getAbsolutePath() on an already-absolute path is a no-op.
			std::string path = isAbsolute(_path) ? getGenericPath(_path) : (exists(_path) ? getAbsolutePath(_path) : getGenericPath(_path));
			// Early return if there are no . or .. components to normalize
			if (path.find("/.") == std::string::npos)
				return path;

			int indexes[32];
			int index = -1;
			char fp[4096];

			int pos = 0;

			bool pointset = false;
			bool twopointset = false;

			for (int i = 0; i < (int)path.size(); i++)
			{
				char c = path[i];

				if (c == '/' || c == '\\')
				{
					if (twopointset)
					{
						if (index > 0)
							pos = indexes[--index] + 1;

						twopointset = false;
						pointset = false;
						continue;
					}
					else if (pointset)
					{
						pos = indexes[index] + 1;
						pointset = false;
						continue;
					}
					else
						indexes[++index] = pos;

					fp[pos++] = '/';
					continue;
				}
				else if (c == '.')
				{
					if (pointset)
					{
						twopointset = true;
						pointset = false;
					}
					else if (index >= 0 && i > 0 && (path[i - 1] == '/' || path[i - 1] == '\\'))
						pointset = true;
				}
				else
				{
					twopointset = false;
					pointset = false;
				}

				fp[pos++] = c;
			}

			fp[pos] = 0;
			return fp;
		}

		std::string getAbsolutePath(const std::string& _path, const std::string& _base)
		{
			if (isAbsolute(_path))
				return getGenericPath(_path);

			return getCanonicalPath(_base + "/" + _path);
		}

		std::string getParent(const std::string& _path)
		{
			for (int i = _path.size() - 1; i > 0; i--)
				if (_path[i] == '/' || _path[i] == '\\')
					return _path.substr(0, i);

			return "";
		}

		std::string getFileName(const std::string& _path)
		{
			for (int i = _path.size() - 1; i > 0; i--)
				if (_path[i] == '/' || _path[i] == '\\')
					return _path.substr(i + 1);

			return _path;
		}

		std::string getStem(const std::string& _path)
		{
			int lastPathSplit = 0;
			int extPos = -1;

			auto* p = _path.c_str();
			for (int i = _path.size() - 1; i >= 0; i--)
			{
				if (extPos < 0 && p[i] == '.')
					extPos = i;

				if (p[i] == '/' || p[i] == '\\')
				{
					lastPathSplit = i + 1;
					break;
				}
			}

			if (extPos < 0)
			{
				if (lastPathSplit == 0)
					return _path;

				return _path.substr(lastPathSplit);
			}

			return _path.substr(lastPathSplit, extPos - lastPathSplit);
		}

		std::string getExtension(const std::string& _path, bool withPoint)
		{
			const char* path = _path.c_str();
			const char* ptr = path + _path.length();

			do
			{
				if (ptr[-1] == '.')
					return withPoint ? ptr - 1 : ptr;

				--ptr;
			} while (ptr > path);

			return "";
		}

	}   // namespace FileSystem
}   // namespace Utils
