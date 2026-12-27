// The C++ code that es-utils/src/nintendo64.rs replaced.
#include "reference/MupenDatabase.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <vector>

namespace fs = std::filesystem;
using reference::MupenDatabase;

namespace
{
	std::string trim(std::string value)
	{
		const auto notSpace = [](unsigned char c)
		{ return std::isspace(c) == 0; };
		value.erase(value.begin(), std::find_if(value.begin(), value.end(), notSpace));
		value.erase(std::find_if(value.rbegin(), value.rend(), notSpace).base(), value.end());
		return value;
	}

	std::string upper(std::string value)
	{
		std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c)
		    { return (char)std::toupper(c); });
		return value;
	}

	std::string crcKey(std::uint32_t crc1, std::uint32_t crc2)
	{
		char buffer[18];
		std::snprintf(buffer, sizeof(buffer), "%08X %08X", crc1, crc2);
		return buffer;
	}

	std::string findDatabaseFile(const std::string& directory)
	{
		if (directory.empty())
			return "";

		const fs::path base(directory);
		for (const fs::path& candidate : {
		         base / "Mupen64plus" / "mupen64plus.ini",
		         base / "mupen64plus" / "mupen64plus.ini",
		         base / "mupen64plus.ini",
		     })
		{
			std::error_code ec;
			if (fs::is_regular_file(candidate, ec))
				return candidate.string();
		}

		return "";
	}

	std::uint64_t modificationStamp(const std::string& path)
	{
		std::error_code ec;
		const auto time = fs::last_write_time(path, ec);
		return ec ? 0 : static_cast<std::uint64_t>(time.time_since_epoch().count());
	}
}   // namespace

MupenDatabase& MupenDatabase::instance()
{
	static MupenDatabase database;
	return database;
}

void MupenDatabase::setDirectory(const std::string& directory)
{
	if (directory == mDirectory)
		return;

	mDirectory = directory;
	mLoaded = false;
	mLoadedFile.clear();
	mLoadedStamp = 0;
	mByMd5.clear();
	mByCrc.clear();
}

void MupenDatabase::load()
{
	const std::string file = findDatabaseFile(mDirectory);
	if (file.empty())
		return;

	const std::uint64_t stamp = modificationStamp(file);
	if (mLoaded && file == mLoadedFile && stamp == mLoadedStamp)
		return;

	mByMd5.clear();
	mByCrc.clear();
	mLoadedFile = file;
	mLoadedStamp = stamp;
	mLoaded = true;

	std::ifstream input(file);
	if (!input)
		return;

	DatabaseEntry* current = nullptr;
	std::string line;
	while (std::getline(input, line))
	{
		line = trim(line);
		if (line.empty() || line.front() == ';' || line.front() == '#')
			continue;

		if (line.front() == '[' && line.back() == ']')
		{
			const std::string md5 = upper(trim(line.substr(1, line.size() - 2)));
			if (md5.size() != 32)
			{
				current = nullptr;
				continue;
			}

			current = &mByMd5[md5];
			current->entry.md5 = md5;
			continue;
		}

		if (current == nullptr)
			continue;

		const std::size_t equal = line.find('=');
		if (equal == std::string::npos)
			continue;

		const std::string key = upper(trim(line.substr(0, equal)));
		const std::string value = trim(line.substr(equal + 1));
		if (key == "GOODNAME")
			current->entry.goodName = value;
		else if (key == "CRC")
			current->crc = upper(value);
		else if (key == "REFMD5")
			current->reference = upper(value);
	}

	for (auto& [md5, entry] : mByMd5)
		if (!entry.crc.empty())
			mByCrc[entry.crc].push_back(md5);

	resolveReferences();
}

void MupenDatabase::resolveReferences()
{
	// References can point at another reference; a few passes cover the database.
	for (int pass = 0; pass < 3; ++pass)
	{
		bool changed = false;
		for (auto& [md5, entry] : mByMd5)
		{
			if (!entry.entry.goodName.empty() || entry.reference.empty())
				continue;

			auto reference = mByMd5.find(entry.reference);
			if (reference != mByMd5.end() && !reference->second.entry.goodName.empty())
			{
				entry.entry.goodName = reference->second.entry.goodName;
				changed = true;
			}
		}

		if (!changed)
			break;
	}
}

std::optional<MupenDatabase::Entry> MupenDatabase::findByCrc(std::uint32_t crc1, std::uint32_t crc2)
{
	load();

	auto found = mByCrc.find(crcKey(crc1, crc2));
	if (found == mByCrc.end() || found->second.size() != 1)
		return std::nullopt;

	auto entry = mByMd5.find(found->second.front());
	if (entry == mByMd5.end())
		return std::nullopt;

	return entry->second.entry;
}

std::optional<MupenDatabase::Entry> MupenDatabase::findByMd5(const std::string& md5)
{
	load();

	auto entry = mByMd5.find(upper(md5));
	if (entry == mByMd5.end())
		return std::nullopt;

	return entry->second.entry;
}
