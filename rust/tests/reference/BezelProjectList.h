#pragma once
#ifndef ES_REFERENCE_BEZEL_PROJECT_LIST_H
#define ES_REFERENCE_BEZEL_PROJECT_LIST_H

#include <map>
#include <string>
#include <vector>

// The C++ code that es-utils/src/bezels.rs replaced.
namespace old_bezelproject
{
	struct System
	{
		std::string name;
		std::string repository;
		std::string folder;
		std::string systemBezel;
	};

	struct Bezel
	{
		std::string md5;
		std::string file;
	};

	std::vector<System> parseSystems(const std::string& text);
	std::vector<Bezel> parseIndex(const std::string& text);
	std::string matchKey(const std::string& fileName);
	std::map<std::string, Bezel> byMatchKey(const std::vector<Bezel>& index);
	std::string bezelUrl(const System& system, const std::string& file);
	std::string systemBezelUrl(const System& system);
	std::string urlEncode(const std::string& s);
	bool isIgnoredFile(const std::string& fileName);
}   // namespace old_bezelproject

#endif   // ES_REFERENCE_BEZEL_PROJECT_LIST_H
