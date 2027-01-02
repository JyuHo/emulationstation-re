#pragma once
#ifndef ES_APP_ROMM_ROMM_SAVE_LAYOUT_INTERNAL_H
#define ES_APP_ROMM_ROMM_SAVE_LAYOUT_INTERNAL_H

#include "romm/RommSaveLayout.h"

#include <string>
#include <utility>
#include <vector>

namespace Romm
{
	namespace detail
	{
		// The files of a local save and their path inside the archive: relative to the save folder
		// for a folder save, just the file name otherwise. Shared by the reader and the packer so
		// that both sides hash the same names.
		std::vector<std::pair<std::string, std::string>> saveMembers(const SaveLayout& layout, const LocalSaveUnit& unit);
	}   // namespace detail
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SAVE_LAYOUT_INTERNAL_H
