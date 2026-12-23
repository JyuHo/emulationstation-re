#include "utils/FileSystemUtil.h"
#include "utils/FileSystemCache.h"
#include "utils/RustText.h"

#include <list>
#include <string>
#include <vector>

namespace Utils
{
	namespace FileSystem
	{
		// File contents. readAllText and readAllLines strip a UTF-8 BOM; the result is empty when a file
		// cannot be read. writeAllText creates the file with the default permissions.
		static EsFileInfo getInfo(const std::string& _path)
		{
			EsFileInfo info{};
			es_file_info(RustText::view(getGenericPath(_path)), &info);
			return info;
		}

		unsigned long long getFileSize(const std::string& _path)
		{
			return getInfo(_path).size;
		}

		Utils::Time::DateTime getFileCreationDate(const std::string& _path)
		{
			return Utils::Time::DateTime(static_cast<time_t>(getInfo(_path).changed));
		}

		Utils::Time::DateTime getFileModificationDate(const std::string& _path)
		{
			return Utils::Time::DateTime(static_cast<time_t>(getInfo(_path).modified));
		}

		std::vector<char> readAllBytes(const std::string& fileName)
		{
			std::vector<char> bytes;
			es_file_bytes(RustText::view(fileName), &bytes, [](void* out, const uint8_t* data, size_t length)
			    { static_cast<std::vector<char>*>(out)->assign(data, data + length); });
			return bytes;
		}

		std::list<std::string> readAllLines(const std::string& fileName)
		{
			std::list<std::string> lines;
			es_file_lines(RustText::view(fileName), &lines, [](void* out, const uint8_t* data, size_t length)
			    { static_cast<std::list<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length); });
			return lines;
		}

		std::string readAllText(const std::string& fileName)
		{
			std::string text;
			es_file_text(RustText::view(fileName), &text, RustText::append);
			return text;
		}

		void writeAllText(const std::string& fileName, const std::string& text)
		{
			es_file_write(RustText::view(fileName), RustText::view(text));
			FileCache::remove(getGenericPath(fileName));
		}
	}   // namespace FileSystem
}   // namespace Utils
