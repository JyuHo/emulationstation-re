#pragma once
#ifndef ES_REFERENCE_FILE_SYSTEM_PATH_H
#define ES_REFERENCE_FILE_SYSTEM_PATH_H

#include <string>
#include <vector>

namespace Reference
{
	namespace FileSystem
	{
		// Given by the test
		bool exists(const std::string& _path);
		const std::string& getHomePath();

		std::vector<std::string> getPathList(const std::string& _path);
		std::string getGenericPath(const std::string& _path);
		std::string getCanonicalPath(const std::string& _path);
		std::string getAbsolutePath(const std::string& _path, const std::string& _base);
		std::string getAbsolutePath(const std::string& _path);   // from the folder the test runs in
		std::string getParent(const std::string& _path);
		std::string getFileName(const std::string& _path);
		std::string getStem(const std::string& _path);
		std::string getExtension(const std::string& _path, bool withPoint = true);
		std::string changeExtension(const std::string& _path, const std::string& extension);
		std::string resolveRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome);
		std::string createRelativePath(const std::string& _path, const std::string& _relativeTo, const bool _allowHome);
		std::string removeCommonPath(const std::string& _path, const std::string& _common, bool& _contains);
		bool isAbsolute(const std::string& _path);
		std::string combine(const std::string& _path, const std::string& filename);
	}   // namespace FileSystem
}   // namespace Reference

#endif   // ES_REFERENCE_FILE_SYSTEM_PATH_H
