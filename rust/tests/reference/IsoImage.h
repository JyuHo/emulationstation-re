#pragma once

#ifndef ES_REFERENCE_ISO_IMAGE_H
#define ES_REFERENCE_ISO_IMAGE_H

#include <cstdint>
#include <string>

// Reading the parts of a PS1/PS2/PSP ISO image that name the game. Only the
// sectors that are needed are read, never the whole image.
namespace reference::IsoImage
{
	// Sector layout of an ISO or raw BIN image.
	bool layout(const std::string& path, std::size_t& sectorSize, std::size_t& dataOffset);

	// Root directory recorded in the primary volume descriptor.
	bool rootDirectory(const std::string& path, std::size_t sectorSize, std::size_t dataOffset,
	    std::uint64_t& extent, std::uint64_t& size);

	// First entry of a directory whose name starts with `wanted`.
	bool findEntry(const std::string& path, std::size_t sectorSize, std::size_t dataOffset,
	    std::uint64_t directoryExtent, std::uint64_t directorySize, const char* wanted,
	    std::uint64_t& extent, std::uint64_t& size);

	// Contents of a file entry.
	bool readFile(const std::string& path, std::uint64_t extent, std::uint64_t size,
	    std::size_t sectorSize, std::size_t dataOffset, std::string& content);

	// "<DISC_ID>_<DISC_VERSION>" from a PSP PARAM.SFO payload.
	std::string parsePspParamSfo(const std::string& sfo);
}   // namespace reference::IsoImage

#endif
