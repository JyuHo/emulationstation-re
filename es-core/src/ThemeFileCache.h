#pragma once
#ifndef ES_CORE_THEME_FILE_CACHE_H
#define ES_CORE_THEME_FILE_CACHE_H

#include <mutex>
#include <string>
#include <unordered_map>

// Caches the text of theme XML documents so repeated theme switches do not hit
// the filesystem for unchanged files. clear() drops every entry.
class ThemeFileCache
{
  public:
	static ThemeFileCache& getInstance()
	{
		if (_instance == nullptr)
			_instance = new ThemeFileCache();

		return *_instance;
	}

  public:
	std::string& getXmlDocument(const std::string& path);
	void clear();

  private:
	std::unordered_map<std::string, std::string> _cache;
	std::mutex _lock;

	static ThemeFileCache* _instance;
};

#endif   // ES_CORE_THEME_FILE_CACHE_H
