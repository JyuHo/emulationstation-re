#pragma once
#ifndef ES_APP_SEVEN_ZIP_H
#define ES_APP_SEVEN_ZIP_H

// The program that reads the .7z archives, and the hash of what they hold.

#include <string>

namespace SevenZip
{
	// 7zr, 7z or 7za: the first one that is installed
	std::string command();

	// The MD5 of what the archive holds, or nothing if it cannot be read
	std::string md5(const std::string& archive);

	// The CRC32 of the first file of the archive, or nothing if it cannot be read
	std::string crc32(const std::string& archive);

	// False without a hash, and for the one of an empty file: ES wrote it for the .7z archives that it could not read
	bool isKnownHash(const std::string& md5);
}   // namespace SevenZip

#endif   // ES_APP_SEVEN_ZIP_H
