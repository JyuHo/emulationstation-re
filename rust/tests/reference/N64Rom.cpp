// The C++ code that es-utils/src/nintendo64.rs replaced.
#include "reference/N64Rom.h"

#include "utils/md5.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <vector>

namespace reference
{
}
using namespace reference;

namespace
{
	enum class ByteOrder
	{
		BigEndian,
		LittleEndian,
		ByteSwapped,
	};

	bool readAt(const std::string& path, std::uint64_t offset, void* buffer, std::size_t size)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return false;

		file.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
		file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
		return file.gcount() == static_cast<std::streamsize>(size);
	}

	bool detectByteOrder(const unsigned char* magic, ByteOrder& order)
	{
		if (magic[0] == 0x80 && magic[1] == 0x37 && magic[2] == 0x12 && magic[3] == 0x40)
			order = ByteOrder::BigEndian;
		else if (magic[0] == 0x40 && magic[1] == 0x12 && magic[2] == 0x37 && magic[3] == 0x80)
			order = ByteOrder::LittleEndian;
		else if (magic[0] == 0x37 && magic[1] == 0x80 && magic[2] == 0x40 && magic[3] == 0x12)
			order = ByteOrder::ByteSwapped;
		else
			return false;

		return true;
	}

	std::uint32_t readBe32(const unsigned char* p)
	{
		return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) |
		    (std::uint32_t(p[2]) << 8u) | std::uint32_t(p[3]);
	}

	// Mupen64Plus swaps the whole image to big-endian before hashing it.
	void canonicalize(unsigned char* data, std::size_t size, ByteOrder order)
	{
		if (order == ByteOrder::BigEndian)
			return;

		const std::size_t step = order == ByteOrder::LittleEndian ? 4 : 2;
		for (std::size_t i = 0; i + step <= size; i += step)
			std::reverse(data + i, data + i + step);
	}

	std::string trimName(const unsigned char* name, std::size_t length)
	{
		std::string result(reinterpret_cast<const char*>(name), length);
		while (!result.empty() && (result.back() == ' ' || result.back() == '\0'))
			result.pop_back();
		return result;
	}
}   // namespace

namespace reference::N64Rom
{
	bool readHeader(const std::string& path, Header& header)
	{
		unsigned char data[0x40];
		if (!readAt(path, 0, data, sizeof(data)))
			return false;

		ByteOrder order;
		if (!detectByteOrder(data, order))
			return false;
		canonicalize(data, sizeof(data), order);

		header.name = trimName(data + 0x20, 20);
		header.crc1 = readBe32(data + 0x10);
		header.crc2 = readBe32(data + 0x14);
		return !header.name.empty();
	}

	bool md5(const std::string& path, std::string& hexDigest)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return false;

		unsigned char magic[4];
		file.read(reinterpret_cast<char*>(magic), sizeof(magic));
		if (file.gcount() != static_cast<std::streamsize>(sizeof(magic)))
			return false;

		ByteOrder order;
		if (!detectByteOrder(magic, order))
			return false;
		file.seekg(0, std::ios::beg);

		MD5 digest;
		std::vector<unsigned char> buffer(64 * 1024);

		while (file)
		{
			file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
			const std::streamsize count = file.gcount();
			if (count <= 0)
				break;

			canonicalize(buffer.data(), static_cast<std::size_t>(count), order);
			digest.update(buffer.data(), static_cast<MD5::size_type>(count));
		}

		digest.finalize();
		hexDigest = digest.hexdigest();
		std::transform(hexDigest.begin(), hexDigest.end(), hexDigest.begin(), [](unsigned char c)
		    { return (char)std::toupper(c); });
		return true;
	}
}   // namespace reference::N64Rom
