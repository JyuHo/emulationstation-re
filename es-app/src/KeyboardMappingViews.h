#pragma once
#ifndef ES_APP_KEYBOARD_MAPPING_VIEWS_H
#define ES_APP_KEYBOARD_MAPPING_VIEWS_H

#include "KeyboardMapping.h"
#include "es_rust.h"

#include <list>
#include <vector>

// The mappings as Rust reads them: they must stay as they are until the call returns
class KeyMappingViews
{
  public:
	void add(size_t player, const KeyMappingFile::PlayerMapping& mappings);
	EsKeyMappings get() const
	{
		return { mMappings.data(), mMappings.size() };
	}

  private:
	EsTexts list(const std::set<std::string>& texts);

	std::list<std::vector<EsText>> mNames;   // the mappings point to them
	std::vector<EsKeyMapping> mMappings;
};

// EsAddKeyMapping for a KeyMappingFile
void addKeyMapping(void* file, const EsKeyMapping* mapping) noexcept;

#endif   // ES_APP_KEYBOARD_MAPPING_VIEWS_H
