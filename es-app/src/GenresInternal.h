#pragma once
#ifndef ES_APP_GENRES_INTERNAL_H
#define ES_APP_GENRES_INTERNAL_H

#include "Genres.h"

#include <map>
#include <string>
#include <vector>

// Name index built from the loaded genres (implemented in GenresNames.cpp): the map is the one
// Genres::init fills, passed explicitly so the public header stays unchanged.
void buildGenreNameIndex(const std::vector<GameGenre*>& genres, std::map<std::string, int>& names);

#endif   // ES_APP_GENRES_INTERNAL_H
