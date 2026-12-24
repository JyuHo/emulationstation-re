#pragma once
#ifndef ES_CORE_UTILS_FILE_SYSTEM_UTIL_H
#define ES_CORE_UTILS_FILE_SYSTEM_UTIL_H

#include <list>
#include <string>
#include <vector>
#include "utils/TimeUtil.h"

namespace Utils
{
	namespace FileSystem
	{
		typedef std::list<std::string> stringList;
		
		stringList  getDirContent      (const std::string& _path, const bool _recursive = false, const bool includeHidden = false);
		std::vector<std::string>  getPathList        (const std::string& _path);
		std::string getCWDPath         ();
		std::string getPreferredPath   (const std::string& _path);
		std::string getGenericPath     (const std::string& _path);
		std::string getEscapedPath     (const std::string& _path);
		std::string getCanonicalPath   (const std::string& _path);
		std::string getAbsolutePath    (const std::string& _path, const std::string& _base = getCWDPath());
		std::string getParent          (const std::string& _path);
		std::string getFileName        (const std::string& _path);
		std::string getStem            (const std::string& _path);
		std::string getExtension       (const std::string& _path, bool withPoint = true);
		std::string resolveRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome);
		std::string createRelativePath (const std::string& _path, const std::string& _relativeTo, const bool _allowHome);
		std::string removeCommonPath   (const std::string& _path, const std::string& _common, bool& _contains);
		std::string resolveSymlink     (const std::string& _path);
		bool        removeFile         (const std::string& _path);
		bool        createDirectory    (const std::string& _path);
		bool        removeDirectory    (const std::string& _path);
		bool        exists             (const std::string& _path, bool enableCache = true);
		bool        isAbsolute         (const std::string& _path);
		bool        isRegularFile      (const std::string& _path);
		bool        isDirectory        (const std::string& _path);
		bool        isSymlink          (const std::string& _path);
		bool        isHidden           (const std::string& _path);

		bool		isImage		       (const std::string& _path);
		bool		isVideo            (const std::string& _path);
		bool		isAudio            (const std::string& _path);
		bool		isSVG			   (const std::string& _path);

		struct FileInfo
		{
		public:
			std::string path;
			bool hidden;
			bool directory;
		};

		typedef std::list<FileInfo> fileList;

		fileList	getDirectoryFiles(const std::string& _path);
		std::string combine(const std::string& _path, const std::string& filename);
		unsigned long long	getFileSize(const std::string& _path);

		Utils::Time::DateTime getFileCreationDate(const std::string& _path);
		Utils::Time::DateTime getFileModificationDate(const std::string& _path);

		std::string	readAllText(const std::string& fileName);
		stringList	readAllLines(const std::string& fileName);
		std::vector<char> readAllBytes(const std::string& fileName);

		void		writeAllText(const std::string& fileName, const std::string& text);
		bool		copyFile(const std::string& src, const std::string& dst);

		enum class FileKind
		{
			Usual,       // it keeps its owner and its rights
			Private,     // it has passwords: only its owner can read it
			Temporary,   // as Usual, for a file written often, that can be lost if the power goes off
		};

		// Writes a file that must not be lost: the old one stays whole if the new one cannot be written
		bool replaceFile(const std::string& path, const std::string& text, FileKind kind = FileKind::Usual);
		// Copies a file that could not be read to its end to "<path>.damaged". False if it cannot be copied: it must not be replaced then
		bool keepDamagedFile(const std::string& path);

		void		deleteDirectoryFiles(const std::string& path, bool deleteDirectory = false);
		bool		renameFile(const std::string& src, const std::string& dst, bool overWrite = true);

		std::string megaBytesToString(unsigned long size);
		std::string kiloBytesToString(unsigned long size);

		std::string getTempPath();
		std::string getPdfTempPath();

		void		preloadFileSystemCache(const std::string& path, bool trySaveStates = true);

		std::string getFileCrc32(const std::string& filename);
		std::string getFileMd5(const std::string& filename);

		std::string changeExtension(const std::string& _path, const std::string& extension);

		class FileSystemCache
		{
		public:
			static void reset();
			static void reset(const std::string& file);
		};

	} // FileSystem::

} // Utils::

#endif // ES_CORE_UTILS_FILE_SYSTEM_UTIL_H
