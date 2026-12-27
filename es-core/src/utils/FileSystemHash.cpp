#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/HexDigest.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Paths.h"
#include "Settings.h"

#include <set>
#include <string>
#include <thread>

namespace Utils
{
	namespace FileSystem
	{
		// Content hashes and media-type checks. Files are read in chunks, so large ROMs are not loaded in memory.
		std::string getFileCrc32(const std::string& filename)
		{
			uint32_t crc = 0;
			return es_file_crc32(RustText::view(filename), &crc) ? Utils::String::toHexString(crc) : "";
		}

		std::string getFileMd5(const std::string& filename)
		{
			uint8_t digest[16];
			return es_md5_file(reinterpret_cast<const uint8_t*>(filename.data()), filename.size(), digest) ? Utils::hexDigest(digest) : "";
		}

		bool isSVG(const std::string& _path)
		{
			return es_path_media(RustText::view(_path)) == ES_MEDIA_SVG;
		}

		bool isImage(const std::string& _path)
		{
			return es_path_media(RustText::view(_path)) == ES_MEDIA_IMAGE;
		}

		bool isVideo(const std::string& _path)
		{
			return es_path_media(RustText::view(_path)) == ES_MEDIA_VIDEO;
		}

		bool isAudio(const std::string& _path)
		{
			return es_path_media(RustText::view(_path)) == ES_MEDIA_AUDIO;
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
