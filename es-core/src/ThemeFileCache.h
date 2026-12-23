#pragma once
#ifndef ES_CORE_THEME_FILE_CACHE_H
#define ES_CORE_THEME_FILE_CACHE_H

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace Utils
{
	namespace Xml
	{
		class Document;
	}   // namespace Xml
}   // namespace Utils

// Caches the parsed theme XML documents: every system reuses the same DOM instead of parsing the
// file again. The documents are shared and read-only: copy a node before changing it.
// clear() drops every entry.
class ThemeFileCache
{
  public:
	static ThemeFileCache& getInstance()
	{
		static ThemeFileCache instance;
		return instance;
	}

	// The parsed document, or an empty one when the file does not parse (not cached)
	std::shared_ptr<const Utils::Xml::Document> getParsedXmlDocument(const std::string& path);
	void clear();

  private:
	std::unordered_map<std::string, std::shared_ptr<const Utils::Xml::Document>> _cache;
	std::mutex _lock;
};

#endif   // ES_CORE_THEME_FILE_CACHE_H
