#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Paths.h"

#include <string>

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

	}   // namespace FileSystem
}   // namespace Utils
