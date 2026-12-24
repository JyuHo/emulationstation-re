#pragma once
#ifndef ES_REFERENCE_MUPEN_DATABASE_H
#define ES_REFERENCE_MUPEN_DATABASE_H

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Reads mupen64plus.ini and returns the good name and MD5 of a ROM from its
// header CRC. The database is keyed by MD5 and also lists the two CRC words.
namespace reference
{
class MupenDatabase
{
  public:
	struct Entry
	{
		std::string md5;
		std::string goodName;
	};

	static MupenDatabase& instance();

	// Directory holding Mupen64plus/mupen64plus.ini; empty clears the database.
	void setDirectory(const std::string& directory);

	// The entry when its CRC pair is unique in the database.
	std::optional<Entry> findByCrc(std::uint32_t crc1, std::uint32_t crc2);
	std::optional<Entry> findByMd5(const std::string& md5);

  private:
	void load();
	void resolveReferences();

	std::string mDirectory;
	std::string mLoadedFile;
	std::uint64_t mLoadedStamp = 0;
	bool mLoaded = false;

	struct DatabaseEntry
	{
		Entry entry;
		std::string crc;
		std::string reference;
	};
	std::map<std::string, DatabaseEntry> mByMd5;
	std::map<std::string, std::vector<std::string>> mByCrc;
};
}   // namespace reference

#endif
