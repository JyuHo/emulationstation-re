#pragma once
#ifndef ES_TESTS_OLD_FILTERS_H
#define ES_TESTS_OLD_FILTERS_H

// The C++ code that es-utils/src/game_filters.rs replaced: FileFilterIndex*.cpp and CollectionFilter*.cpp

#include "FileFilterIndex.h"
#include "MetaData.h"
#include "es_rust.h"
#include "utils/XmlDocument.h"

#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

enum OldFileType
{
	GAME = 1,
	FOLDER = 2,
	PLACEHOLDER = 3
};

namespace OldFilters
{
	// What the filters read in a FileData
	struct OldGame
	{
		MetaDataList metadata{ GAME_METADATA };
		std::string name;
		std::string system;
		OldFileType type = GAME;
		std::set<std::string> medias;   // the fields whose file exists
		std::set<EsGameTrait> traits;
		std::vector<OldGame*> children;

		OldFileType getType() const { return type; }
		const std::vector<OldGame*>& getChildren() const { return children; }
		MetaDataList& getMetadata() { return metadata; }
		std::string getMetadata(MetaDataId id) const { return metadata.get(id); }
		bool has(EsGameTrait what) const { return traits.count(what) > 0; }
		bool hasCheevos() const { return has(EsGameTrait::Achievements); }
		bool isRemote() const { return has(EsGameTrait::Remote); }
		bool isVerticalArcadeGame() const { return has(EsGameTrait::Vertical); }
		bool isLightGunGame() const { return has(EsGameTrait::LightGun); }
		bool isWheelGame() const { return has(EsGameTrait::Wheel); }
		bool isTrackballGame() const { return has(EsGameTrait::Trackball); }
		bool isSpinnerGame() const { return has(EsGameTrait::Spinner); }
		bool hasAnyMedia() const { return has(EsGameTrait::AnyMedia); }
		std::pair<int, int> parsePlayersRange() const;
	};

	// The genres, by their ids
	struct Genre
	{
		int parentId = 0;
		std::string name;
	};
	extern std::map<int, Genre> genres;
	extern const EsGenres* genreNames;
	extern bool isChinese;
	extern bool hasRomm;
	extern std::vector<std::string> tags;

	std::string genreStringFromIds(const std::vector<std::string>& ids);

struct FilterDataDecl
{
	FilterIndexType type;                                   // type of filter
	std::map<std::string, int>* allIndexKeys;               // all possible filters for this type
	bool* filteredByRef;                                    // is it filtered by this type
	std::unordered_set<std::string>* currentFilteredKeys;   // current keys being filtered for
	std::string primaryKey;                                 // primary key in metadata
	bool hasSecondaryKey;                                   // has secondary key for comparison
	std::string secondaryKey;                               // what's the secondary key
	std::string menuLabel;                                  // text to show in menu
};

class FileFilterIndex
{
	friend class CollectionFilter;

  public:
	FileFilterIndex();
	virtual ~FileFilterIndex();

	void addToIndex(OldGame* game);
	void removeFromIndex(OldGame* game);
	void setFilter(FilterIndexType type, std::vector<std::string>* values);
	std::unordered_set<std::string>* getFilter(FilterIndexType type);

	void clearAllFilters();

	virtual int showFile(OldGame* game);
	virtual bool isFiltered()
	{
		return (!mTextFilter.empty() || filterByGenre || filterByPlayers || filterByPubDev || filterByFamily || filterByTag || filterByRatings || filterByFavorites || filterByKidGame || filterByPlayed || filterByLang || filterByRegion || filterByYear || filterByCheevos || filterByVertical || filterByLightGun || filterByWheel || filterByTrackball || filterBySpinner || filterByHasMedia || filterByMissingMedia || filterByDownloaded);
	};

	bool isKeyBeingFilteredBy(const std::string& key, FilterIndexType type);
	std::vector<FilterDataDecl> getFilterDataDecls();

	void importIndex(FileFilterIndex* indexToImport);
	void copyFrom(FileFilterIndex* indexToImport);

	void resetIndex();
	void resetFilters();
	void setUIModeFilters();

	void setTextFilter(const std::string& text, bool useRelevancy = false);
	inline const std::string getTextFilter()
	{
		return mTextFilter;
	}
	inline bool hasRelevency()
	{
		return !mTextFilter.empty() && mUseRelevency;
	}

	std::string getDisplayLabel(bool includeText = false);

  public:
	// std::vector<FilterDataDecl> filterDataDecl;
	std::map<int, FilterDataDecl> mFilterDecl;

	std::string getIndexableKey(OldGame* game, FilterIndexType type, bool getSecondary);
	int getTextScore(OldGame* game);
	bool passesActiveFilters(OldGame* game);

	void manageGenreEntryInIndex(OldGame* game, bool remove = false);
	void manageFamilyEntryInIndex(OldGame* game, bool remove = false);
	void managePlayerEntryInIndex(OldGame* game, bool remove = false);
	void managePubDevEntryInIndex(OldGame* game, bool remove = false);
	void manageYearEntryInIndex(OldGame* game, bool remove = false);
	void manageIndexEntry(std::map<std::string, int>* index, const std::string& key, bool remove, bool forceUnknown = false);

	void manageLangEntryInIndex(OldGame* game, bool remove = false);
	void manageRegionEntryInIndex(OldGame* game, bool remove = false);

	void clearIndex(std::map<std::string, int> indexMap);

	bool filterByGenre;
	bool filterByFamily;
	bool filterByPlayers;
	bool filterByPubDev;
	bool filterByRatings;
	bool filterByFavorites;
	bool filterByYear;
	bool filterByKidGame;
	bool filterByPlayed;
	bool filterByLang;
	bool filterByRegion;
	bool filterByCheevos;
	bool filterByVertical;
	bool filterByLightGun;
	bool filterByWheel;
	bool filterByTrackball;
	bool filterBySpinner;
	bool filterByHasMedia;
	bool filterByMissingMedia;
	bool filterByDownloaded;
	bool filterByTag;

	std::map<std::string, int> tagIndexAllKeys;
	std::map<std::string, int> genreIndexAllKeys;
	std::map<std::string, int> familyIndexAllKeys;
	std::map<std::string, int> playersIndexAllKeys;
	std::map<std::string, int> pubDevIndexAllKeys;
	std::map<std::string, int> ratingsIndexAllKeys;
	std::map<std::string, int> favoritesIndexAllKeys;
	std::map<std::string, int> yearIndexAllKeys;
	std::map<std::string, int> kidGameIndexAllKeys;
	std::map<std::string, int> playedIndexAllKeys;
	std::map<std::string, int> langIndexAllKeys;
	std::map<std::string, int> regionIndexAllKeys;
	std::map<std::string, int> cheevosIndexAllKeys;
	std::map<std::string, int> verticalIndexAllKeys;
	std::map<std::string, int> lightGunIndexAllKeys;
	std::map<std::string, int> wheelIndexAllKeys;
	std::map<std::string, int> trackballIndexAllKeys;
	std::map<std::string, int> spinnerIndexAllKeys;
	std::map<std::string, int> hasMediasIndexAllKeys;
	std::map<std::string, int> missingMediasIndexAllKeys;
	std::map<std::string, int> downloadedIndexAllKeys;

	std::unordered_set<std::string> tagIndexFilteredKeys;
	std::unordered_set<std::string> genreIndexFilteredKeys;
	std::unordered_set<std::string> familyIndexFilteredKeys;
	std::unordered_set<std::string> playersIndexFilteredKeys;
	std::unordered_set<std::string> pubDevIndexFilteredKeys;
	std::unordered_set<std::string> ratingsIndexFilteredKeys;
	std::unordered_set<std::string> favoritesIndexFilteredKeys;
	std::unordered_set<std::string> yearIndexFilteredKeys;
	std::unordered_set<std::string> kidGameIndexFilteredKeys;
	std::unordered_set<std::string> playedIndexFilteredKeys;
	std::unordered_set<std::string> langIndexFilteredKeys;
	std::unordered_set<std::string> regionIndexFilteredKeys;
	std::unordered_set<std::string> cheevosIndexFilteredKeys;
	std::unordered_set<std::string> verticalIndexFilteredKeys;
	std::unordered_set<std::string> lightGunIndexFilteredKeys;
	std::unordered_set<std::string> wheelIndexFilteredKeys;
	std::unordered_set<std::string> trackballIndexFilteredKeys;
	std::unordered_set<std::string> spinnerIndexFilteredKeys;
	std::unordered_set<std::string> hasMediaIndexFilteredKeys;
	std::unordered_set<std::string> missingMediaIndexFilteredKeys;
	std::unordered_set<std::string> downloadedIndexFilteredKeys;

	std::string mTextFilter;
	bool mUseRelevency;
};

class CollectionFilter : public FileFilterIndex
{
  public:

	void load(const Utils::Xml::Node& root);
	void save(Utils::Xml::Node& root);

	int showFile(OldGame* game) override;
	bool isFiltered() override;

	bool isSystemSelected(const std::string& name);
	void setSystemSelected(const std::string& name, bool value);
	void resetSystemFilter();

  public:
	std::string mName;
	std::string mPath;
	std::unordered_set<std::string> mSystemFilter;
};

}   // namespace OldFilters

#endif   // ES_TESTS_OLD_FILTERS_H
