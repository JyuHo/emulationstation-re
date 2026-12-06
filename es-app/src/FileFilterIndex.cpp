#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "views/UIModeController.h"
#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#include <pugixml/src/pugixml.hpp>

#include "SystemData.h"
#include "FileData.h"
#include "CollectionSystemManager.h"
#include "Genres.h"
#include "SystemConf.h"
#include "FileTag.h"

#define UNKNOWN_LABEL "UNKNOWN"
#define INCLUDE_UNKNOWN false;

FileFilterIndex::FileFilterIndex()
    : filterByGenre(false), filterByFamily(false), filterByPlayers(false), filterByPubDev(false), filterByRatings(false), filterByFavorites(false), filterByYear(false), filterByKidGame(false), filterByPlayed(false), filterByLang(false), filterByRegion(false), filterByCheevos(false), filterByVertical(false), filterByLightGun(false), filterByWheel(false), filterByTrackball(false), filterBySpinner(false), filterByHasMedia(false), filterByMissingMedia(false), filterByDownloaded(false), filterByTag(false)
{
	clearAllFilters();
	FilterDataDecl filterDecls[] = {
	// type		//allKeys		//filteredBy		//filteredKeys		//primaryKey	//hasSecondaryKey	//secondaryKey	//menuLabel
#include "FileFilterIndexDecls.inc"
	};

	std::vector<FilterDataDecl> filterDataDecl = std::vector<FilterDataDecl>(filterDecls, filterDecls + sizeof(filterDecls) / sizeof(filterDecls[0]));
	for (const auto& decl : filterDataDecl)
		mFilterDecl[(int)decl.type] = decl;

	resetIndex();
}

FileFilterIndex::~FileFilterIndex()
{
	resetIndex();
}

std::vector<FilterDataDecl> FileFilterIndex::getFilterDataDecls()
{
	std::vector<FilterDataDecl> ret;
	for (const auto& it : mFilterDecl)
		ret.push_back(it.second);
	return ret;
}
