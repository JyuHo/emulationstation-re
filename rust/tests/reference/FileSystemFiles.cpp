// The C++ code of Utils::FileSystem that es-utils/src/files.rs replaced, and the CRC-32 of miniz.
#include "FileSystemFiles.h"
#include "StringUtil.h"
#include "utils/FileSystemUtil.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

namespace Reference
{
	namespace FileSystem
	{
    static uint32_t mz_crc32(uint32_t crc, const uint8_t *ptr, size_t buf_len)
    {
        static const uint32_t s_crc32[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                               0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };
        uint32_t crcu32 = (uint32_t)crc;
        if (!ptr)
            return 0;
        crcu32 = ~crcu32;
        while (buf_len--)
        {
            uint8_t b = *ptr++;
            crcu32 = (crcu32 >> 4) ^ s_crc32[(crcu32 & 0xF) ^ (b & 0xF)];
            crcu32 = (crcu32 >> 4) ^ s_crc32[(crcu32 & 0xF) ^ (b >> 4)];
        }
        return ~crcu32;
    }

		unsigned long long getFileSize(const std::string& _path)
		{
			std::string path = Utils::FileSystem::getGenericPath(_path);
			struct stat64 info;

			// check if stat64 succeeded
			if ((stat64(path.c_str(), &info) == 0))
				return (unsigned long long)info.st_size;

			return 0;
		}

		static void skipUtf8Bom(std::ifstream& file)
		{
			if (!file.is_open())
				return;

			char bom[3];
			if (file.read(bom, 3) && bom[0] == '\xEF' && bom[1] == '\xBB' && bom[2] == '\xBF')
				return;

			file.seekg(0);
		}

		std::vector<char> readAllBytes(const std::string& fileName)
		{
			std::ifstream file(fileName, std::ios::binary | std::ios::ate);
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

			std::ifstream file(fileName);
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
			std::ifstream t(fileName);

			skipUtf8Bom(t);

			std::stringstream buffer;
			buffer << t.rdbuf();
			return buffer.str();
		}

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

		std::string getFileCrc32(const std::string& filename)
		{
			std::string hex;

			FILE* file = fopen(filename.c_str(), "rb");
			if (file)
			{
// Retroarch CRC calculations are limited in size. See encoding_crc32.c
#define CRC32_BUFFER_SIZE 1048576
#define CRC32_MAX_MB 64

				char* buffer = new char[CRC32_BUFFER_SIZE];
				if (buffer)
				{
					size_t size;
					unsigned int file_crc32 = 0;

					for (int i = 0; i < CRC32_MAX_MB; i++)
					{
						size = fread(buffer, 1, CRC32_BUFFER_SIZE, file);   // NOLINT
						if (size == 0)
							break;

						file_crc32 = mz_crc32(file_crc32, (const uint8_t*)buffer, size);
					}

					hex = Reference::String::toHexString(file_crc32);

					delete[] buffer;
				}

				fclose(file);
			}

			return hex;
		}

		bool copyFile(const std::string& src, const std::string& dst)
		{
			std::string path = Utils::FileSystem::getGenericPath(src);
			std::string pathD = Utils::FileSystem::getGenericPath(dst);

			// don't remove if it doesn't exists
			if (!Utils::FileSystem::exists(path, false))
				return true;

			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(pathD));

			char buf[512];
			size_t size;

			FILE* source = fopen(path.c_str(), "rb");
			if (source == nullptr)
				return false;

			FILE* dest = fopen(pathD.c_str(), "wb");
			if (dest == nullptr)
			{
				fclose(source);
				return false;
			}

			while ((size = fread(buf, 1, 512, source)))   // NOLINT
				fwrite(buf, 1, size, dest);

			fclose(dest);
			fclose(source);


			return true;
		}   // removeFile
	}   // namespace FileSystem
}   // namespace Reference
