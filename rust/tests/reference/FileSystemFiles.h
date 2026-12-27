#pragma once
#ifndef ES_REFERENCE_FILE_SYSTEM_FILES_H
#define ES_REFERENCE_FILE_SYSTEM_FILES_H

#include <list>
#include <string>
#include <vector>

namespace Reference
{
	namespace FileSystem
	{
		unsigned long long getFileSize(const std::string& _path);
		std::vector<char> readAllBytes(const std::string& fileName);
		std::list<std::string> readAllLines(const std::string& fileName);
		std::string readAllText(const std::string& fileName);
		std::string megaBytesToString(unsigned long size);
		std::string kiloBytesToString(unsigned long size);
		std::string getFileCrc32(const std::string& filename);
		bool copyFile(const std::string& src, const std::string& dst);
	}   // namespace FileSystem
}   // namespace Reference

#endif   // ES_REFERENCE_FILE_SYSTEM_FILES_H
