#pragma once
#ifndef ES_CORE_THEME_EXCEPTION_H
#define ES_CORE_THEME_EXCEPTION_H

#include <stdexcept>

// Why a theme cannot be used. The message tells which file, and the ones that include it.
class ThemeException : public std::runtime_error
{
  public:
	using std::runtime_error::runtime_error;
};

#endif   // ES_CORE_THEME_EXCEPTION_H
