#pragma once
#ifndef ES_APP_META_DATA_INTERNAL_H
#define ES_APP_META_DATA_INTERNAL_H

#include "MetaData.h"

#include <map>
#include <string>

// The declaration table and its lookup maps are private to the metadata implementation. They are
// built once by initMetadata and read by the XML and import halves, which only need these lookups.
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

#endif   // ES_APP_META_DATA_INTERNAL_H
