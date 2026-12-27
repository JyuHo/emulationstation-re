// The C++ code that es-utils/src/game_id.rs replaced.
#include "reference/N3dsRom.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace reference
{
}
using namespace reference;

namespace
{
	bool readAt(const std::string& path, std::uint64_t offset, void* buffer, std::size_t size)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return false;

		file.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
		file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
		return file.gcount() == static_cast<std::streamsize>(size);
	}

	std::uint32_t readLe32(const unsigned char* p)
	{
		return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8u) |
		    (static_cast<std::uint32_t>(p[2]) << 16u) | (static_cast<std::uint32_t>(p[3]) << 24u);
	}

	std::uint64_t readLe64(const unsigned char* p)
	{
		std::uint64_t value = 0;
		for (int i = 7; i >= 0; --i)
			value = (value << 8u) | p[i];
		return value;
	}

	bool isNcch(const unsigned char* data, std::size_t size)
	{
		return size >= 0x120 && std::memcmp(data + 0x100, "NCCH", 4) == 0;
	}

	std::string formatProgramId(std::uint64_t value)
	{
		char buffer[17];
		std::snprintf(buffer, sizeof(buffer), "%016llX", static_cast<unsigned long long>(value));
		return buffer;
	}
}   // namespace

namespace reference::N3dsRom
{
	// NCSD: "NCSD" magic at 0x100, first partition offset at 0x120 in 512-byte
	// media units. That partition is an NCCH, whose program ID is at 0x118.
	// .cxi and .app files are a single NCCH at offset 0.
	bool programId(const std::string& path, std::string& id)
	{
		unsigned char header[0x200];
		if (!readAt(path, 0, header, sizeof(header)))
			return false;

		if (isNcch(header, sizeof(header)))
		{
			id = formatProgramId(readLe64(header + 0x118));
			return true;
		}

		if (std::memcmp(header + 0x100, "NCSD", 4) != 0)
			return false;

		// First partition of the NCSD, in 512-byte media units.
		const std::uint32_t partitionOffset = readLe32(header + 0x120);
		const std::uint64_t ncchOffset = static_cast<std::uint64_t>(partitionOffset) * 512;

		unsigned char ncch[0x120];
		if (!readAt(path, ncchOffset, ncch, sizeof(ncch)) || !isNcch(ncch, sizeof(ncch)))
			return false;

		id = formatProgramId(readLe64(ncch + 0x118));
		return true;
	}
}   // namespace reference::N3dsRom
