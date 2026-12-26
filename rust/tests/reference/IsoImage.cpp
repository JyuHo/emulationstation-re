// The C++ code that es-utils/src/iso.rs replaced.
#include "reference/IsoImage.h"

// Minimal ISO9660 reader used to find the disc id of PSP and PlayStation images. It detects the
// sector size of raw BIN dumps, walks the primary volume descriptor and root directory, and
// reads the small files that carry the id. No full filesystem is mounted or extracted.

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <vector>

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

	std::uint16_t readLe16(const unsigned char* p)
	{
		return static_cast<std::uint16_t>(static_cast<unsigned int>(p[0]) |
		    (static_cast<unsigned int>(p[1]) << 8u));
	}

	std::uint32_t readLe32(const unsigned char* p)
	{
		return static_cast<std::uint32_t>(p[0]) |
		    (static_cast<std::uint32_t>(p[1]) << 8u) |
		    (static_cast<std::uint32_t>(p[2]) << 16u) |
		    (static_cast<std::uint32_t>(p[3]) << 24u);
	}

	bool readSector(const std::string& path, std::uint64_t lba, std::size_t sectorSize, std::size_t dataOffset,
	    unsigned char* buffer, std::size_t size)
	{
		return readAt(path, lba * sectorSize + dataOffset, buffer, size);
	}

	std::string extensionOf(const std::string& path)
	{
		const size_t dot = path.find_last_of('.');
		if (dot == std::string::npos)
			return "";

		std::string ext = path.substr(dot);
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c)
		    { return (char)std::tolower(c); });
		return ext;
	}
}   // namespace

namespace reference::IsoImage
{
	bool layout(const std::string& path, std::size_t& sectorSize, std::size_t& dataOffset)
	{
		const std::string ext = extensionOf(path);

		sectorSize = 2048;
		dataOffset = 0;

		if (ext == ".iso" || ext == ".img")
			return true;

		if (ext != ".bin")
			return false;   // CHD/CSO/CUE containers need a decompressor.

		// Raw CD images are usually 2352 bytes per sector; plain data BINs
		// are 2048. Detect by file size rather than guessing.
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		if (!file)
			return false;
		const std::uint64_t size = (std::uint64_t)file.tellg();
		if (size % 2352 == 0)
		{
			sectorSize = 2352;
			dataOffset = 16;
			return true;
		}
		if (size % 2048 == 0)
			return true;

		return false;
	}

	bool rootDirectory(const std::string& path, std::size_t sectorSize, std::size_t dataOffset,
	    std::uint64_t& extent, std::uint64_t& size)
	{
		unsigned char pvd[2048];
		if (!readSector(path, 16, sectorSize, dataOffset, pvd, sizeof(pvd)))
			return false;

		if (std::memcmp(pvd + 1, "CD001", 5) != 0)
			return false;

		const unsigned char* root = pvd + 156;
		extent = readLe32(root + 2);
		size = readLe32(root + 10);
		return size >= 34 && size <= 64 * 1024 * 1024;
	}

	bool findEntry(const std::string& path, std::size_t sectorSize, std::size_t dataOffset,
	    std::uint64_t directoryExtent, std::uint64_t directorySize, const char* wanted,
	    std::uint64_t& extent, std::uint64_t& size)
	{
		std::vector<unsigned char> directory((size_t)directorySize);
		std::uint64_t done = 0;
		while (done < directorySize)
		{
			const std::size_t chunk = (std::size_t)std::min<std::uint64_t>(2048, directorySize - done);
			if (!readSector(path, directoryExtent + done / 2048, sectorSize, dataOffset, directory.data() + done, chunk))
				return false;
			done += chunk;
		}

		done = 0;
		while (done + 33 < directorySize)
		{
			const unsigned char* record = directory.data() + done;
			const std::size_t recordLength = record[0];
			if (recordLength < 33 || done + recordLength > directorySize)
				break;

			const std::size_t nameLength = record[32];
			if (nameLength > 0 && 33 + nameLength <= recordLength)
			{
				std::string name(reinterpret_cast<const char*>(record + 33), nameLength);
				std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c)
				    { return (char)std::toupper(c); });

				if (name.rfind(wanted, 0) == 0)
				{
					extent = readLe32(record + 2);
					size = readLe32(record + 10);
					return true;
				}
			}

			done += recordLength;
		}

		return false;
	}

	bool readFile(const std::string& path, std::uint64_t extent, std::uint64_t size,
	    std::size_t sectorSize, std::size_t dataOffset, std::string& content)
	{
		content.clear();   // without a reserve: the size of a damaged disc can be up to 4 GB

		std::vector<unsigned char> sector(2048);
		for (std::uint64_t done = 0; done < size; done += 2048)
		{
			if (!readSector(path, extent + done / 2048, sectorSize, dataOffset, sector.data(), sector.size()))
				return false;

			const std::size_t chunk = (std::size_t)std::min<std::uint64_t>(2048, size - done);
			content.append(reinterpret_cast<const char*>(sector.data()), chunk);
		}

		return true;
	}

	std::string parsePspParamSfo(const std::string& sfo)
	{
		const auto* data = reinterpret_cast<const unsigned char*>(sfo.data());
		const std::size_t size = sfo.size();

		if (size < 20 || std::memcmp(data, "\0PSF", 4) != 0)
			return "";

		const std::uint32_t keyTable = readLe32(data + 8);
		const std::uint32_t dataTable = readLe32(data + 12);
		const std::uint32_t count = readLe32(data + 16);
		if (count == 0 || count > 4096 || keyTable >= size || dataTable > size)
			return "";

		std::string discId;
		std::string discVersion;

		for (std::uint32_t i = 0; i < count; ++i)
		{
			const std::size_t entryOffset = 20 + (std::size_t)i * 16;
			if (entryOffset > size || size - entryOffset < 16)
				break;

			const unsigned char* entry = data + entryOffset;
			const std::size_t keyOffset = readLe16(entry);
			const std::uint32_t valueLength = readLe32(entry + 4);
			const std::uint32_t valueOffset = readLe32(entry + 12);
			const std::size_t keyPosition = keyTable + keyOffset;

			if (keyPosition >= size)
				continue;

			const char* key = reinterpret_cast<const char*>(data + keyPosition);
			const char* keyEnd = static_cast<const char*>(std::memchr(key, '\0', size - keyPosition));
			if (keyEnd == nullptr)
				continue;

			const std::string name(key, keyEnd - key);
			if (name != "DISC_ID" && name != "DISC_VERSION")
				continue;

			if (valueOffset > size - dataTable || valueLength > size - dataTable - valueOffset)
				continue;

			std::string value(reinterpret_cast<const char*>(data + dataTable + valueOffset), valueLength);
			value.erase(std::remove(value.begin(), value.end(), '\0'), value.end());

			if (name == "DISC_ID")
				discId = value;
			else
				discVersion = value;
		}

		if (discId.empty())
			return "";

		return discId + "_" + (discVersion.empty() ? "1.00" : discVersion);
	}
}   // namespace reference::IsoImage
