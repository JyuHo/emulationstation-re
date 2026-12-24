// The C++ code that es-utils/src/nintendo64.rs replaced.
#include "reference/N64Identity.h"

#include "reference/MupenDatabase.h"
#include "reference/N64Rom.h"

#include <filesystem>
#include <map>
#include <mutex>

namespace reference
{
}
using namespace reference;

namespace
{
	struct Identity
	{
		bool valid = false;
		std::string name;
		std::string goodName;
		std::string md5;
		std::uint64_t size = 0;
		std::uint64_t stamp = 0;
	};

	std::mutex sMutex;
	std::map<std::string, Identity> sCache;
	std::string sDatabaseDirectory;

	std::uint64_t fileSize(const std::string& path)
	{
		std::error_code ec;
		const auto size = std::filesystem::file_size(path, ec);
		return ec ? 0 : static_cast<std::uint64_t>(size);
	}

	std::uint64_t fileStamp(const std::string& path)
	{
		std::error_code ec;
		const auto time = std::filesystem::last_write_time(path, ec);
		return ec ? 0 : static_cast<std::uint64_t>(time.time_since_epoch().count());
	}

	Identity buildIdentity(const std::string& path)
	{
		Identity identity;
		N64Rom::Header header;
		if (!N64Rom::readHeader(path, header))
			return identity;

		identity.name = header.name;

		if (auto entry = MupenDatabase::instance().findByCrc(header.crc1, header.crc2))
		{
			identity.md5 = entry->md5;
			identity.goodName = entry->goodName;
		}
		else if (N64Rom::md5(path, identity.md5))
		{
			if (auto entry = MupenDatabase::instance().findByMd5(identity.md5))
				identity.goodName = entry->goodName;
		}

		if (identity.goodName.empty())
			identity.goodName = header.name + " (unknown rom)";

		identity.valid = !identity.name.empty();
		return identity;
	}

	const Identity& identify(const std::string& path)
	{
		std::lock_guard<std::mutex> lock(sMutex);

		const std::uint64_t size = fileSize(path);
		const std::uint64_t stamp = fileStamp(path);

		auto found = sCache.find(path);
		if (found != sCache.end() && found->second.size == size && found->second.stamp == stamp)
			return found->second;

		Identity identity = buildIdentity(path);
		identity.size = size;
		identity.stamp = stamp;
		return sCache[path] = std::move(identity);
	}
}   // namespace

namespace reference::N64Identity
{
	void setDatabaseDirectory(const std::string& directory)
	{
		std::lock_guard<std::mutex> lock(sMutex);
		if (directory == sDatabaseDirectory)
			return;

		sDatabaseDirectory = directory;
		MupenDatabase::instance().setDirectory(directory);
		sCache.clear();
	}

	std::string statePrefix(const std::string& romPath)
	{
		const Identity& identity = identify(romPath);
		if (!identity.valid || identity.md5.size() < 8)
			return "";

		return identity.goodName.substr(0, 32) + "-" + identity.md5.substr(0, 8);
	}

	std::string stateName(const std::string& romPath)
	{
		const Identity& identity = identify(romPath);
		return identity.valid ? identity.name : "";
	}

	std::string goodName(const std::string& romPath)
	{
		const Identity& identity = identify(romPath);
		return identity.valid ? identity.goodName : "";
	}
}   // namespace reference::N64Identity
