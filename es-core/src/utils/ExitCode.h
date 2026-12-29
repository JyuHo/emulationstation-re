#pragma once
#ifndef ES_CORE_UTILS_EXIT_CODE_H
#define ES_CORE_UTILS_EXIT_CODE_H

#include <cstdlib>

namespace Utils
{
	// The exit code in what system() and pclose() return: Windows gives it as it is
	inline int exitCode(int status)
	{
#ifdef _WIN32
		return status;
#else
		return WIFEXITED(status) ? WEXITSTATUS(status) : status;
#endif
	}
}   // namespace Utils

#endif   // ES_CORE_UTILS_EXIT_CODE_H
