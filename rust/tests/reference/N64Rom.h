#pragma once
#ifndef ES_REFERENCE_N64_ROM_H
#define ES_REFERENCE_N64_ROM_H

#include <cstdint>
#include <string>

// The Nintendo 64 ROM header and the canonical MD5 Mupen64Plus uses for its
// state and save file names.
namespace reference::N64Rom
{
	struct Header
	{
		std::string name;   // 20-byte internal name, trailing spaces removed
		std::uint32_t crc1 = 0;
		std::uint32_t crc2 = 0;
	};

	// Reads the header from a .z64, .n64 or .v64 image.
	bool readHeader(const std::string& path, Header& header);

	// MD5 of the ROM in its canonical big-endian order, uppercase.
	bool md5(const std::string& path, std::string& hexDigest);
}   // namespace reference::N64Rom

#endif
