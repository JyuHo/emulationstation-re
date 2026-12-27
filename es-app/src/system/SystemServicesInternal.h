#pragma once
#ifndef ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
#define ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H

#include "es_rust.h"

#include <sys/types.h>

#include <string>
#include <vector>

// Helpers shared by the service files: process spawning, and the reading of what the commands answer, that is in Rust
// (rust/es-utils/src/services.rs).
namespace SystemServices
{
	namespace Detail
	{
		std::vector<std::string> list(EsServiceList what, const std::string& text, const std::string& name = "");
		std::string value(EsServiceValue what, const std::string& text, const std::string& name = "");

		// Starts argv[0] from $PATH with stdout on a pipe (or /dev/null when outFd is null).
		pid_t spawn(const std::vector<std::string>& argv, int* outFd);
		int waitFor(pid_t pid);
	}   // namespace Detail
}   // namespace SystemServices

#endif   // ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
