#pragma once
#ifndef ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
#define ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H

#include "es_rust.h"
#include "utils/RustText.h"

#include <sys/types.h>

#include <string>
#include <vector>

// Helpers shared by the service files: process spawning, and the reading of what the commands answer, that is in Rust
// (rust/es-utils/src/services.rs).
namespace SystemServices
{
	namespace Detail
	{
		inline std::vector<std::string> list(EsServiceList what, const std::string& text, const std::string& name = "")
		{
			std::vector<std::string> items;
			es_service_list(what, Utils::RustText::view(text), Utils::RustText::view(name), &items, Utils::RustText::addItem);
			return items;
		}

		inline std::string value(EsServiceValue what, const std::string& text, const std::string& name = "")
		{
			std::string result;
			es_service_value(what, Utils::RustText::view(text), Utils::RustText::view(name), &result, Utils::RustText::append);
			return result;
		}

		// Starts argv[0] from $PATH with stdout on a pipe (or /dev/null when outFd is null).
		pid_t spawn(const std::vector<std::string>& argv, int* outFd);
		int waitFor(pid_t pid);
	}   // namespace Detail
}   // namespace SystemServices

#endif   // ES_APP_SYSTEM_SYSTEM_SERVICES_INTERNAL_H
