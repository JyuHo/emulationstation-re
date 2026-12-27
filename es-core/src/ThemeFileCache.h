#pragma once
#ifndef ES_CORE_THEME_FILE_CACHE_H
#define ES_CORE_THEME_FILE_CACHE_H

#include "es_rust_theme.h"

// The files of the themes, that are read once for all the systems (rust/es-utils/src/theme/files.rs).
// clear() is for the files that the user changed.
class ThemeFileCache
{
  public:
	static ThemeFileCache& getInstance()
	{
		static ThemeFileCache instance;
		return instance;
	}

	void clear()
	{
		es_theme_forget_files();
	}
};

#endif   // ES_CORE_THEME_FILE_CACHE_H
