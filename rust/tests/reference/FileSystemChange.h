#pragma once
#ifndef ES_REFERENCE_FILE_SYSTEM_CHANGE_H
#define ES_REFERENCE_FILE_SYSTEM_CHANGE_H

#include <string>

namespace Reference
{
	namespace FileSystem
	{
		bool removeDirectory(const std::string& _path);
		bool removeFile(const std::string& _path);
		bool createDirectory(const std::string& _path);
		bool renameFile(const std::string& src, const std::string& dst, bool overWrite = true);
		void deleteDirectoryFiles(const std::string& path, bool deleteDirectory = false);
		std::string getFileMd5(const std::string& filename);
		bool isSVG(const std::string& _path);
		bool isImage(const std::string& _path);
		bool isVideo(const std::string& _path);
		bool isAudio(const std::string& _path);
	}   // namespace FileSystem
}   // namespace Reference

#endif   // ES_REFERENCE_FILE_SYSTEM_CHANGE_H
