// The C++ code that es-utils/src/game_id.rs replaced.
#include "reference/GameIdentity.h"

#include "reference/IsoImage.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <regex>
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

}   // namespace

namespace reference::GameIdentity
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

	static bool readSystemCnf(const std::string& path, std::string& content)
	{
		std::size_t sectorSize = 0;
		std::size_t dataOffset = 0;
		std::uint64_t rootExtent = 0;
		std::uint64_t rootSize = 0;
		std::uint64_t extent = 0;
		std::uint64_t size = 0;

		return IsoImage::layout(path, sectorSize, dataOffset) &&
		    IsoImage::rootDirectory(path, sectorSize, dataOffset, rootExtent, rootSize) &&
		    IsoImage::findEntry(path, sectorSize, dataOffset, rootExtent, rootSize, "SYSTEM.CNF", extent, size) &&
		    size > 0 && size < 1024 * 1024 &&
		    IsoImage::readFile(path, extent, size, sectorSize, dataOffset, content);
	}

	static bool readPspParamSfo(const std::string& path, std::string& content)
	{
		std::size_t sectorSize = 0;
		std::size_t dataOffset = 0;
		std::uint64_t rootExtent = 0;
		std::uint64_t rootSize = 0;
		std::uint64_t gameExtent = 0;
		std::uint64_t gameSize = 0;
		std::uint64_t extent = 0;
		std::uint64_t size = 0;

		return IsoImage::layout(path, sectorSize, dataOffset) &&
		    IsoImage::rootDirectory(path, sectorSize, dataOffset, rootExtent, rootSize) &&
		    IsoImage::findEntry(path, sectorSize, dataOffset, rootExtent, rootSize, "PSP_GAME", gameExtent, gameSize) &&
		    IsoImage::findEntry(path, sectorSize, dataOffset, gameExtent, gameSize, "PARAM.SFO", extent, size) &&
		    size > 0 && size < 1024 * 1024 &&
		    IsoImage::readFile(path, extent, size, sectorSize, dataOffset, content);
	}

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

	std::string parsePspParamSfo(const std::string& sfo)
	{
		return IsoImage::parsePspParamSfo(sfo);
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

	std::string pspStatePrefix(const std::string& path)
	{
		std::string content;
		return readPspParamSfo(path, content) ? parsePspParamSfo(content) : "";
	}
}   // namespace reference::GameIdentity
