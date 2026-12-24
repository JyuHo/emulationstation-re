#pragma once
#ifndef ES_REFERENCE_BEZEL_PROJECT_LIST_H
#define ES_REFERENCE_BEZEL_PROJECT_LIST_H

#include "bezels/BezelProjectList.h"

// The C++ code that es-utils/src/bezels.rs replaced.
namespace old_bezelproject
{
	std::vector<bezelproject::System> parseSystems(const std::string& text);
	std::vector<bezelproject::Bezel> parseIndex(const std::string& text);
	std::string matchKey(const std::string& fileName);
	std::string bezelUrl(const bezelproject::System& system, const std::string& file);
	std::string systemBezelUrl(const bezelproject::System& system);
	std::string urlEncode(const std::string& s);
	bool isIgnoredFile(const std::string& fileName);
}   // namespace old_bezelproject

#endif   // ES_REFERENCE_BEZEL_PROJECT_LIST_H
