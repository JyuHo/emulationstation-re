#pragma once
#ifndef ES_TESTS_OLD_META_DATA_H
#define ES_TESTS_OLD_META_DATA_H

// The C++ code that es-utils/src/metadata.rs replaced: MetaData*.cpp. The system only gives its folder.

#include "MetaData.h"
#include "utils/TimeUtil.h"
#include "utils/XmlDocument.h"

#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace OldMetaData
{
extern int parentChanges;   // the calls of GameVersions::invalidate

struct OldSystem
{
	std::string folder;
	const std::string& getStartPath() const { return folder; }
};

class MetaDataList
{
public:
	static void initMetadata();

	void loadFromXML(MetaDataListType type, const Utils::Xml::Node& node, const OldSystem* system);
	void appendToXML(Utils::Xml::Node& parent, bool ignoreDefaults, const std::string& relativeTo, bool fullPaths = false) const;

	void migrate(const Utils::Xml::Node& node);

	MetaDataList(MetaDataListType type);
	
	void set(MetaDataId id, const std::string& value);

	const std::string get(MetaDataId id, bool resolveRelativePaths = true) const;
	
	void set(const std::string& key, const std::string& value);
	const std::string get(const std::string& key, bool resolveRelativePaths = true) const;

	int getInt(MetaDataId id) const;
	float getFloat(MetaDataId id) const;

	MetaDataType getType(MetaDataId id) const;
	MetaDataType getType(const std::string name) const;

	MetaDataId getId(const std::string& key) const;

	bool wasChanged() const;
	void resetChangedFlag();
	void setDirty()
	{ 
		mWasChanged = true; 
	}

	inline MetaDataListType getType() const { return mType; }
	static const std::vector<MetaDataDecl>& getMDD() { return mMetaDataDecls; }
	inline const std::string& getName() const { return mName; }

	bool exists(const std::string& key) const;

	void importScrappedMetadata(const MetaDataList& source);

	std::string getRelativeRootPath();

	void setScrapeDate(const std::string& scraper);
	Utils::Time::DateTime* getScrapeDate(const std::string& scraper);

private:
	std::map<int, Utils::Time::DateTime> mScrapeDates;

	std::string		mName;
	MetaDataListType mType;
//	std::map<MetaDataId, std::string> mMap;
	bool mWasChanged;
	const OldSystem*		mRelativeTo;
	
	int8_t mIndices[MetaDataIdCount];
	std::vector<std::string> mValues;

	static std::vector<MetaDataDecl> mMetaDataDecls;

	std::vector<std::tuple<std::string, std::string, bool>> mUnKnownElements;
};


namespace MetaDataDetail
{
	// Index of the declaration in getMDD(), or -1 when the id has no declaration.
	int indexOf(MetaDataId id);

	// Default value and declared type of an id. Only valid after initMetadata.
	const std::string& defaultValue(MetaDataId id);
	MetaDataType valueType(MetaDataId id);

	// Whether a gamelist tag or attribute is a known metadata key.
	bool isKnownKey(const std::string& key);

	// Scrapers stored in a <scrap> entry, by name and by their stable numeric id.
	const std::map<std::string, int>& scraperIds();
	int scraperId(const std::string& name);   // -1 when unknown
	std::string scraperName(int id);          // "" when unknown
}   // namespace MetaDataDetail

}   // namespace OldMetaData

#endif   // ES_TESTS_OLD_META_DATA_H
