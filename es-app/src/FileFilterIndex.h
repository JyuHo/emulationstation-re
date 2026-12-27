#pragma once
#ifndef ES_APP_FILE_FILTER_INDEX_H
#define ES_APP_FILE_FILTER_INDEX_H

#include "es_rust_text.h"

#include <memory>
#include <string>
#include <vector>

class FileData;
class SystemData;

// Of es_rust.h
struct EsFilters;
enum class EsGameTrait : uint8_t;
enum class EsFilterMode : uint8_t;

enum FilterIndexType
{
	NONE = 0,
	GENRE_FILTER = 1,
	FAMILY_FILTER = 2,
	PLAYER_FILTER = 3,
	PUBDEV_FILTER = 21,
	RATINGS_FILTER = 5,
	YEAR_FILTER = 6,
	KIDGAME_FILTER = 7,
	HIDDEN_FILTER = 8,
	PLAYED_FILTER = 9,
	LANG_FILTER = 10,
	REGION_FILTER = 11,
	FAVORITES_FILTER = 12,
	CHEEVOS_FILTER = 13,
	VERTICAL_FILTER = 14,
	LIGHTGUN_FILTER = 15,
	WHEEL_FILTER = 16,
	HASMEDIA_FILTER = 17,
	MISSING_MEDIA_FILTER = 18,
	TRACKBALL_FILTER = 19,
	SPINNER_FILTER = 20,
	TAG_FILTER = 4,
	// "Downloaded" : NO = RomM game not on this device yet.
	// Negative on purpose : the filter screen lists filters by this value and, in Basic/Kid modes,
	// hides the last ones. A value above 21 would change which existing filters get hidden.
	ROMM_FILTER = -1
};

// A filter of the menu
struct FilterDataDecl
{
	FilterIndexType type;
	std::string menuLabel;
};

// The filters of a list of games: the values that its games have, and those that the user chose. They are in Rust:
// rust/es-utils/src/game_filters.rs
class FileFilterIndex
{
  public:
	FileFilterIndex();
	FileFilterIndex(const FileFilterIndex&) = delete;
	FileFilterIndex& operator=(const FileFilterIndex&) = delete;
	virtual ~FileFilterIndex() = default;

	void addToIndex(FileData* game);
	void removeFromIndex(FileData* game);

	// Only keeps the known values. No values, or a null pointer, turns the filter off
	void setFilter(FilterIndexType type, const std::vector<std::string>* values);
	bool isFilteredBy(FilterIndexType type) const;
	bool isKeyBeingFilteredBy(const std::string& key, FilterIndexType type) const;

	// The values that the menu shows, and those that are chosen
	std::vector<std::string> getKnownValues(FilterIndexType type) const;
	std::vector<std::string> getFilterValues(FilterIndexType type) const;

	// In the order of the menu
	static std::vector<FilterDataDecl> getFilterDataDecls(EsFilterMode mode);

	// 0 if the game is hidden. With a search by relevancy, the smallest is the best. A folder is shown if one of its
	// games is
	int showFile(FileData* game) const;
	bool isFiltered() const;

	// Adds the values of another list, without what is chosen there
	void importIndex(const FileFilterIndex* indexToImport);
	// Takes the values, the choices and the search of another list
	void copyFrom(const FileFilterIndex* indexToImport);

	// Forgets the games, the choices and the search
	void resetIndex();
	// Forgets the choices and the search
	void resetFilters();
	void setUIModeFilters();

	void setTextFilter(const std::string& text, bool useRelevancy = false);
	std::string getTextFilter() const;
	bool hasRelevency() const;

	std::string getDisplayLabel(bool includeText = false) const;

	// For Rust: the game is a FileData
	static bool hasTrait(const void* game, EsGameTrait what);

  protected:
	std::unique_ptr<EsFilters, void (*)(EsFilters*)> mFilters;

  private:
	static bool hasMedia(const void* game, EsText key);
};

// The filters of a dynamic collection, saved in a file (.xcc). It can also be limited to some systems
class CollectionFilter : public FileFilterIndex
{
  public:
	bool create(const std::string& name);
	bool createFromSystem(const std::string& name, SystemData* system);

	bool load(const std::string& file);
	bool save() const;

	// All of them are if none was chosen
	bool isSystemSelected(const std::string& name) const;
	void setSystemSelected(const std::string& name, bool value);
	void resetSystemFilter();

  private:
	std::string mName;
	std::string mPath;
};

#endif   // ES_APP_FILE_FILTER_INDEX_H
