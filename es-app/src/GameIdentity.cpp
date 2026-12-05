#include "GameIdentity.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <regex>
#include <vector>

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

	bool isGameId(const std::string& id)
	{
		if (id.size() != 6)
			return false;

		return std::all_of(id.cbegin(), id.cend(), [](unsigned char c)
		    { return std::isalnum(c) != 0; });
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

	std::uint32_t readLe32(const unsigned char* p)
	{
		return static_cast<std::uint32_t>(p[0]) |
		    (static_cast<std::uint32_t>(p[1]) << 8u) |
		    (static_cast<std::uint32_t>(p[2]) << 16u) |
		    (static_cast<std::uint32_t>(p[3]) << 24u);
	}

	bool readIsoSector(const std::string& path, std::uint64_t lba, std::size_t sectorSize, std::size_t dataOffset, unsigned char* buffer, std::size_t size)
	{
		return readAt(path, lba * sectorSize + dataOffset, buffer, size);
	}

	bool readIsoFile(const std::string& path, std::uint64_t extent, std::uint64_t size,
	    std::size_t sectorSize, std::size_t dataOffset, std::string& content)
	{
		content.clear();
		content.reserve((size_t)size);

		std::vector<unsigned char> sector(2048);
		for (std::uint64_t done = 0; done < size; done += 2048)
		{
			if (!readIsoSector(path, extent + done / 2048, sectorSize, dataOffset, sector.data(), sector.size()))
				return false;

			const std::size_t chunk = (std::size_t)std::min<std::uint64_t>(2048, size - done);
			content.append(reinterpret_cast<const char*>(sector.data()), chunk);
		}

		return true;
	}
}   // namespace

namespace GameIdentity
{
	std::string dolphinGameId(const std::string& path)
	{
		const std::string ext = extensionOf(path);
		char id[6] = { 0 };

		// RVZ and WIA store the first 0x80 bytes of the disc at 0x58:
		// wia_file_head_t (0x48) + disc_type/compression/level/chunk_size (0x10).
		if (ext == ".rvz" || ext == ".wia")
		{
			if (!readAt(path, 0x58, id, sizeof(id)))
				return "";
		}
		else if (ext == ".iso" || ext == ".gcm")
		{
			if (!readAt(path, 0, id, sizeof(id)))
				return "";
		}
		else
			return "";   // GCZ/CISO/WBFS need a decompressor; leave them unindexed.

		std::string result(id, sizeof(id));
		return isGameId(result) ? result : "";
	}

	namespace
	{
		// Reads SYSTEM.CNF from a PS1/PS2 ISO or a raw BIN image.
		bool readSystemCnf(const std::string& path, std::string& content)
		{
			const std::string ext = extensionOf(path);

			std::size_t sectorSize = 2048;
			std::size_t dataOffset = 0;

			if (ext == ".iso" || ext == ".img")
			{
				sectorSize = 2048;
				dataOffset = 0;
			}
			else if (ext == ".bin")
			{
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
				}
				else if (size % 2048 == 0)
				{
					sectorSize = 2048;
					dataOffset = 0;
				}
				else
					return false;
			}
			else
				return false;   // CHD/CSO/CUE containers need a decompressor.

			unsigned char pvd[2048];
			if (!readIsoSector(path, 16, sectorSize, dataOffset, pvd, sizeof(pvd)))
				return false;

			if (std::memcmp(pvd + 1, "CD001", 5) != 0)
				return false;

			const unsigned char* root = pvd + 156;
			const std::uint64_t rootExtent = readLe32(root + 2);
			const std::uint64_t rootSize = readLe32(root + 10);
			if (rootSize < 34 || rootSize > 64 * 1024 * 1024)
				return false;

			std::vector<unsigned char> directory((size_t)rootSize);
			std::uint64_t done = 0;
			while (done < rootSize)
			{
				const std::size_t chunk = (std::size_t)std::min<std::uint64_t>(2048, rootSize - done);
				if (!readIsoSector(path, rootExtent + done / 2048, sectorSize, dataOffset, directory.data() + done, chunk))
					return false;
				done += chunk;
			}

			done = 0;
			while (done + 33 < rootSize)
			{
				const unsigned char* record = directory.data() + done;
				const std::size_t recordLength = record[0];
				if (recordLength < 33 || done + recordLength > rootSize)
					break;

				const std::size_t nameLength = record[32];
				if (nameLength > 0 && 33 + nameLength <= recordLength)
				{
					std::string name(reinterpret_cast<const char*>(record + 33), nameLength);
					std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c)
					    { return (char)std::toupper(c); });

					if (name.rfind("SYSTEM.CNF", 0) == 0)
					{
						const std::uint64_t extent = readLe32(record + 2);
						const std::uint64_t size = readLe32(record + 10);
						if (size > 0 && size < 1024 * 1024 && readIsoFile(path, extent, size, sectorSize, dataOffset, content))
							return true;
						return false;
					}
				}

				done += recordLength;
			}

			return false;
		}
	}   // namespace

	static std::string parseSerial(const std::string& systemCnf, const char* bootKey)
	{
		std::regex bootLine(std::string(bootKey) + "\\s*=\\s*cdrom0?:[\\\\/]?([^;\\r\\n]+)", std::regex::icase);
		std::smatch match;
		if (!std::regex_search(systemCnf, match, bootLine))
			return "";

		std::string serial = match[1].str();
		serial.erase(std::remove_if(serial.begin(), serial.end(), [](unsigned char c)
		                 { return std::isspace(c) != 0; }),
		    serial.end());
		std::transform(serial.begin(), serial.end(), serial.begin(), [](unsigned char c)
		    { return (char)std::toupper(c); });

		// SYSTEM.CNF uses SLUS_214.23; the emulators' state files use SLUS-21423.
		std::replace(serial.begin(), serial.end(), '_', '-');
		serial.erase(std::remove(serial.begin(), serial.end(), '.'), serial.end());

		return serial;
	}

	std::string parsePs2Serial(const std::string& systemCnf)
	{
		return parseSerial(systemCnf, "BOOT2");
	}

	std::string parsePs1Serial(const std::string& systemCnf)
	{
		return parseSerial(systemCnf, "BOOT");
	}

	std::string ps2Serial(const std::string& path)
	{
		std::string content;
		return readSystemCnf(path, content) ? parsePs2Serial(content) : "";
	}

	std::string ps1Serial(const std::string& path)
	{
		std::string content;
		return readSystemCnf(path, content) ? parsePs1Serial(content) : "";
	}
}   // namespace GameIdentity
