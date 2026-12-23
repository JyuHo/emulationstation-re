#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Paths.h"

#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace Utils
{
	namespace FileSystem
	{

		std::string changeExtension(const std::string& _path, const std::string& extension)
		{
			std::string out;
			es_path_change_extension(RustText::view(_path), RustText::view(extension), &out, RustText::append);
			return out;
		}

		std::string resolveRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome)
		{
			std::string out;
			const EsText home = _allowHome ? RustText::view(Paths::getHomePath()) : EsText{};
			const bool unfinished = es_path_resolve(RustText::view(_path), RustText::view(_relativeTo), home, &out, RustText::append);
			return unfinished ? getCanonicalPath(out) : out;
		}

		std::string createRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome)
		{
			std::string out;
			const EsText home = _allowHome ? RustText::view(Paths::getHomePath()) : EsText{};
			es_path_create_relative(RustText::view(_path), RustText::view(_relativeTo), home, &out, RustText::append);
			return out;
		}

		std::string removeCommonPath(const std::string& _path, const std::string& _common, bool& _contains)
		{
			EsText rest{};
			_contains = es_path_remove_common(RustText::view(_path), RustText::view(_common), &rest);
			return RustText::text(rest);
		}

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
