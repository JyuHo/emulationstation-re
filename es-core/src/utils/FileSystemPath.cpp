#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>
#include <unistd.h>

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
#ifdef _WIN32
			return Utils::String::replace(_path, "/", "\\");   // some programs refuse C:/
#else
			return _path;
#endif
		}

		std::string getGenericPath(const std::string& _path)
		{
			std::string out;
			es_path_generic(RustText::view(_path), &out, RustText::append);
			return out;
		}

		std::string getEscapedPath(const std::string& _path)
		{
			// file names come from disk, gamelists or RomM: none of their characters may reach the shell
			return Utils::String::shellEscape(getGenericPath(_path));
		}

		std::string getCanonicalPath(const std::string& _path)
		{
			// temporary hack for builtin resources
			if (_path.size() >= 2 && _path[0] == ':' && _path[1] == '/')
				return _path;

			// For absolute paths, skip the stat — exists() is only needed to resolve
			// relative paths, and getAbsolutePath() on an already-absolute path is a no-op.
			std::string path = isAbsolute(_path) ? getGenericPath(_path) : (exists(_path) ? getAbsolutePath(_path) : getGenericPath(_path));
			std::string out;
			es_path_normalize(RustText::view(path), &out, RustText::append);
			return out;
		}

		std::string getAbsolutePath(const std::string& _path, const std::string& _base)
		{
			if (isAbsolute(_path))
				return getGenericPath(_path);

			return getCanonicalPath(_base + "/" + _path);
		}

		std::string getParent(const std::string& _path)
		{
			return RustText::text(es_path_parent(RustText::view(_path)));
		}

		std::string getFileName(const std::string& _path)
		{
			return RustText::text(es_path_file_name(RustText::view(_path)));
		}

		std::string getStem(const std::string& _path)
		{
			return RustText::text(es_path_stem(RustText::view(_path)));
		}

		std::string getExtension(const std::string& _path, bool withPoint)
		{
			return RustText::text(es_path_extension(RustText::view(_path), withPoint));
		}

		bool isAbsolute(const std::string& _path)
		{
			return es_path_is_absolute(RustText::view(_path));
		}

		std::vector<std::string> getPathList(const std::string& _path)
		{
			std::vector<std::string> names;
			es_path_names(RustText::view(_path), &names, RustText::addItem);
			return names;
		}

		// Joins a folder and a name with a single separator
		std::string combine(const std::string& _path, const std::string& filename)
		{
			std::string out;
			es_path_combine(RustText::view(_path), RustText::view(filename), &out, RustText::append);
			return out;
		}

	}   // namespace FileSystem
}   // namespace Utils
