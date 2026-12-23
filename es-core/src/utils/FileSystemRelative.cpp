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

		std::string changeExtension(const std::string& _path, const std::string& extension)
		{
			if (_path.empty())
				return _path;

			std::string str = _path;
			int length = _path.length();
			while (--length >= 0)
			{
				char ch = _path[length];
				if (ch == '.')
				{
					str = _path.substr(0, length);
					break;
				}

				if (((ch == '/') || (ch == '\\')) || (ch == ':'))
					break;
			}

			if (extension.empty())
				return str;

			if (extension.length() == 0 || extension[0] != '.')
				str = str + ".";

			return str + extension;
		}

		std::string resolveRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome)
		{
			// nothing to resolve
			if (!_path.length())
				return _path;

			if (_path.length() == 1 && _path[0] == '.')
				return getGenericPath(_relativeTo);

			// replace '.' with relativeTo
			if ((_path[0] == '.') && (_path[1] == '/' || _path[1] == '\\'))
			{
				if (_path[2] == '.' && (_path[3] == '.' || _path[3] == '/' || _path[3] == '\\'))   // ./.. or ././ ?
					return getCanonicalPath(_relativeTo + &(_path[1]));

				return getGenericPath(_relativeTo + &(_path[1]));
			}

			// replace '~' with homePath
			if (_allowHome && (_path[0] == '~') && (_path[1] == '/' || _path[1] == '\\'))
				return getCanonicalPath(Paths::getHomePath() + &(_path[1]));

			// nothing to resolve
			return getGenericPath(_path);

		}   // resolveRelativePath

		std::string createRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome)
		{
			if (_relativeTo.empty())
				return _path;

			if (_path[0] == '.' && _path[1] == '/')
				return _path;

			if (_path == _relativeTo)
				return "";

			bool contains = false;
			std::string path = removeCommonPath(_path, _relativeTo, contains);

			if (contains)
			{
				// success
				return ("./" + path);
			}

			if (_allowHome)
			{
				auto from_dirs = getPathList(Paths::getHomePath());
				auto to_dirs = getPathList(_path);

				if (from_dirs.size() == 0 || to_dirs.size() == 0 || from_dirs[0] != to_dirs[0])
					return path;

				std::string output;
				output.reserve(_path.size());
				output = "~/";

				std::vector<std::string>::const_iterator to_it = to_dirs.begin(), to_end = to_dirs.end(), from_it = from_dirs.begin(), from_end = from_dirs.end();

				while ((to_it != to_end) && (from_it != from_end) && *to_it == *from_it)
				{
					++to_it;
					++from_it;
				}

				while (from_it != from_end)
				{
					output += "../";
					++from_it;
				}

				while (to_it != to_end)
				{
					output += *to_it;
					++to_it;

					if (to_it != to_end)
						output += "/";   // NOLINT
				}

				return output;
			}

			// nothing to resolve
			return path;

		}   // createRelativePath

		std::string removeCommonPath(const std::string& _path, const std::string& _common, bool& _contains)
		{
			std::string path = _path;   // getGenericPath(_path);
			// std::string common = isDirectory(_common) ? getGenericPath(_common) : getParent(_common);

			// check if path contains common, as a whole folder: "gba/x" is not in "gb"
			if (path.find(_common) == 0 && path != _common)
			{
				const bool isFolder = _common.empty() || _common.back() == '/';
				const char next = path[_common.length()];
				if (isFolder || next == '/' || next == '\\')
				{
					_contains = true;
					return path.substr(_common.length() + (isFolder ? 0 : 1));
				}
			}

			// it didn't
			_contains = false;
			return path;

		}   // removeCommonPath

		std::string resolveSymlink(const std::string& _path)
		{
			std::string path = getGenericPath(_path);
			std::string resolved;

			struct stat info;

			// check if lstat succeeded
			if (lstat(path.c_str(), &info) == 0)
			{
				resolved.resize(4096);

				int cnt = readlink(path.c_str(), (char*)resolved.data(), resolved.size());
				if (cnt > 0)
				{
					resolved.resize(cnt);

					if (resolved[0] == '/')
						resolved = getGenericPath(resolved);
					else
						resolved = getAbsolutePath(resolved, getParent(path));
				}
			}

			// return resolved path
			return resolved;

		}   // resolveSymlink

	}   // namespace FileSystem
}   // namespace Utils
