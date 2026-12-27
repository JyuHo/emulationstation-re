#pragma once
#ifndef ES_REFERENCE_FILE_SYSTEM_DISK_H
#define ES_REFERENCE_FILE_SYSTEM_DISK_H

#include "utils/FileSystemUtil.h"

#include <string>

namespace Reference
{
	namespace FileSystem
	{
		using Utils::FileSystem::FileInfo;
		using Utils::FileSystem::fileList;
		using Utils::FileSystem::stringList;

		bool exists(const std::string& _path, bool enableCache = true);
		bool isRegularFile(const std::string& _path);
		bool isDirectory(const std::string& _path);
		bool isSymlink(const std::string& _path);
		bool isHidden(const std::string& _path);
		stringList getDirContent(const std::string& _path, const bool _recursive = false, const bool includeHidden = false);
		fileList getDirectoryFiles(const std::string& _path);
		void forget(const std::string& path);
		void forgetAll();
	}   // namespace FileSystem
}   // namespace Reference

#endif   // ES_REFERENCE_FILE_SYSTEM_DISK_H
