#pragma once
#ifndef ES_CORE_THEME_HOST_H
#define ES_CORE_THEME_HOST_H

#include "es_rust_theme.h"

#include <string>

// What the code that reads the themes, in Rust, asks to the rest of ES
class ThemeHost
{
  public:
	ThemeHost();

	const EsThemeHost* get() const
	{
		return &mHost;
	}

  private:
	std::string mArchitecture;
	std::string mThemes;
	EsThemeHost mHost;
};

#endif   // ES_CORE_THEME_HOST_H
