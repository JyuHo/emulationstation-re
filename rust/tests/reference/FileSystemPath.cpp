// The C++ code of Utils::FileSystem that es-utils/src/path.rs replaced. exists() and the home folder come from the test.
#include "FileSystemPath.h"
#include "StringUtil.h"

namespace Reference
{
	namespace FileSystem
	{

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
				return getCanonicalPath(getHomePath() + &(_path[1]));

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
				auto from_dirs = getPathList(getHomePath());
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

			// check if path contains common
			if (path.find(_common) == 0 && path != _common)
			{
				_contains = true;
				int trailingSlash = _common.find_last_of('/') == (_common.length() - 1) ? 0 : 1;
				return path.substr(_common.length() + trailingSlash);
			}

			// it didn't
			_contains = false;
			return path;

		}   // removeCommonPath

		bool isAbsolute(const std::string& _path)
		{
			if (_path.size() >= 2 && _path[0] == ':' && _path[1] == '/')
				return true;

			std::string path = getGenericPath(_path);

			return ((path.size() > 0) && (path[0] == '/'));

		}   // isAbsolute

		std::vector<std::string> getPathList(const std::string& _path)
		{
			std::vector<std::string> pathList;
			std::string path = getGenericPath(_path);
			size_t start = 0;
			size_t end = 0;

			// split at '/'
			while ((end = path.find("/", start)) != std::string::npos)   // NOLINT
			{
				if (end != start)
					pathList.push_back(std::string(path, start, end - start));

				start = end + 1;
			}

			// add last folder / file to pathList
			if (start != path.size())
				pathList.push_back(std::string(path, start, path.size() - start));

			// return the path list
			return pathList;

		}   // getPathList

		std::string combine(const std::string& _path, const std::string& filename)
		{
			std::string gp = getGenericPath(_path);

			if (Reference::String::startsWith(filename, "/.."))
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
			else if (Reference::String::endsWith(gp, ":/"))
				return gp + filename;
			else if (Reference::String::endsWith(gp, ":"))
				return gp + "/" + filename;

			if (!Reference::String::endsWith(gp, "/") && !Reference::String::endsWith(gp, "\\"))
				if (!Reference::String::startsWith(filename, "/") && !Reference::String::startsWith(filename, "\\"))
					gp += "/";   // NOLINT

			return gp + filename;
		}

	}   // namespace FileSystem
}   // namespace Reference
