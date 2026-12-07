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

		// Content hashes and media-type checks. CRC32 and MD5 stream the file in
		// chunks so large ROMs are not loaded in memory; extension checks only
		// look at the suffix and are case-insensitive.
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

						file_crc32 = Utils::Zip::ZipFile::computeCRC(file_crc32, buffer, size);
					}

					hex = Utils::String::toHexString(file_crc32);

					delete[] buffer;
				}

				fclose(file);
			}

			return hex;
		}

		std::string getFileMd5(const std::string& filename)
		{
			std::string hex;

			FILE* file = fopen(filename.c_str(), "rb");
			if (file)
			{
#define CRCBUFFERSIZE 64 * 1024
				char* buffer = new char[CRCBUFFERSIZE];

				if (buffer)
				{
					MD5 md5;

					size_t size;
					while ((size = fread(buffer, 1, CRCBUFFERSIZE, file)))   // NOLINT
						md5.update(buffer, size);

					md5.finalize();
					hex = md5.hexdigest();

					delete[] buffer;
				}

				fclose(file);
			}

			return hex;
		}

		static std::set<std::string> _imageExtensions = { ".jpg", ".png", ".jpeg", ".gif", ".webp" };                                                                 // NOLINT
		static std::set<std::string> _videoExtensions = { ".mp4", ".avi", ".mkv", ".webm" };                                                                          // NOLINT
		static std::set<std::string> _audioExtensions = { ".mp3", ".wav", ".ogg", ".flac", ".mod", ".xm", ".stm", ".s3m", ".far", ".it", ".669", ".mtm", ".opus" };   // NOLINT

		bool isSVG(const std::string& _path)
		{
			return Utils::String::toLower(Utils::FileSystem::getExtension(_path)) == ".svg";
		}

		bool isImage(const std::string& _path)
		{
			return _imageExtensions.find(Utils::String::toLower(Utils::FileSystem::getExtension(_path))) != _imageExtensions.cend();
		}

		bool isVideo(const std::string& _path)
		{
			return _videoExtensions.find(Utils::String::toLower(Utils::FileSystem::getExtension(_path))) != _videoExtensions.cend();
		}

		bool isAudio(const std::string& _path)
		{
			return _audioExtensions.find(Utils::String::toLower(Utils::FileSystem::getExtension(_path))) != _audioExtensions.cend();
		}

		void preloadFileSystemCache(const std::string& path, bool trySaveStates)
		{
			if (path.empty())
				return;

			if (!Settings::UseFileCache())
				return;

			static std::set<std::string> preloaded;

			if (preloaded.find(path) != preloaded.cend())
				return;

			preloaded.insert(path);

			auto doWork = [trySaveStates](std::string* dir)
			{
				if (trySaveStates)
				{
					std::string systemName = Utils::FileSystem::getFileName(*dir);
					Utils::FileSystem::getDirContent(Utils::FileSystem::combine(Paths::getSavesPath(), systemName), true);
				}

				Utils::FileSystem::getDirContent(Utils::FileSystem::combine(*dir, "/images"));
				Utils::FileSystem::getDirContent(Utils::FileSystem::combine(*dir, "/videos"));
				Utils::FileSystem::getDirContent(Utils::FileSystem::combine(*dir, "/manuals"));

				delete dir;
			};

			std::thread thread(doWork, new std::string(path));

			thread.detach();
		}

	}   // namespace FileSystem
}   // namespace Utils
