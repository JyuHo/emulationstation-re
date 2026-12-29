#pragma once
#ifndef ES_CORE_UTILS_ENVIRONMENT_H
#define ES_CORE_UTILS_ENVIRONMENT_H

#include <cstdlib>
#include <string>

namespace Utils
{
	// Sets a variable for ES and the programs it starts
	inline void setEnvironment(const std::string& name, const std::string& value)
	{
#ifdef _WIN32
		_putenv_s(name.c_str(), value.c_str());
#else
		setenv(name.c_str(), value.c_str(), 1);
#endif
	}
}   // namespace Utils

#endif   // ES_CORE_UTILS_ENVIRONMENT_H
