// The C++ code of Utils::FileSystem that es-utils/src/change.rs replaced, and what it told of the extensions.
#include "FileSystemChange.h"
#include "FileSystemDisk.h"
#include "utils/StringUtil.h"
#include "utils/md5.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace Reference
{
	namespace FileSystem
	{
		using Utils::FileSystem::getExtension;
		using Utils::FileSystem::getGenericPath;
		using Utils::FileSystem::getParent;

		bool removeDirectory(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			forget(path);
			return (rmdir(path.c_str()) == 0);
		}

		bool removeFile(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't remove if it doesn't exists
			if (!exists(path, false))
				return true;

			forget(path);
			if (isDirectory(_path))
				return (rmdir(path.c_str()) == 0);

			// try to remove file
			return (unlink(path.c_str()) == 0);

		}   // removeFile

		bool createDirectory(const std::string& _path)
		{
			std::string path = getGenericPath(_path);

			// don't create if it already exists
			if (exists(path, false))
				return true;

			forget(path);

			// try to create directory
			if (mkdir(path.c_str(), 0755) == 0)
				return true;

			// failed to create directory, try to create the parent
			std::string parent = getParent(path);

			// only try to create parent if it's not identical to path
			if (parent != path)
				createDirectory(parent);

			// try to create directory again now that the parent should exist
			if (mkdir(path.c_str(), 0755) == 0)
				return true;

			return false;
		}   // createDirectory

		bool renameFile(const std::string& src, const std::string& dst, bool overWrite)
		{
			std::string path = getGenericPath(src);
			if (!exists(path, false))
				return true;

			if (overWrite && exists(dst, false))
				removeFile(dst);

			forget(path);
			forget(dst);

			return std::rename(src.c_str(), dst.c_str()) == 0;
		}

		void deleteDirectoryFiles(const std::string& path, bool deleteDirectory)
		{
			std::vector<std::string> directories;

			auto files = getDirContent(path, true, true);
			std::reverse(std::begin(files), std::end(files));
			for (auto file : files)   // NOLINT
			{
				if (isDirectory(file))
					directories.push_back(file);
				else
					removeFile(file);
			}

			for (auto file : directories)   // NOLINT
				removeDirectory(file);

			if (deleteDirectory)
				removeDirectory(path);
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
			return Utils::String::toLower(getExtension(_path)) == ".svg";
		}

		bool isImage(const std::string& _path)
		{
			return _imageExtensions.find(Utils::String::toLower(getExtension(_path))) != _imageExtensions.cend();
		}

		bool isVideo(const std::string& _path)
		{
			return _videoExtensions.find(Utils::String::toLower(getExtension(_path))) != _videoExtensions.cend();
		}

		bool isAudio(const std::string& _path)
		{
			return _audioExtensions.find(Utils::String::toLower(getExtension(_path))) != _audioExtensions.cend();
		}
	}   // namespace FileSystem
}   // namespace Reference
