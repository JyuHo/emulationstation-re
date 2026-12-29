#pragma once
#ifndef ES_APP_GAME_TREE_H
#define ES_APP_GAME_TREE_H

#include "es_rust_game_tree.h"

#include <vector>

namespace GameTree
{
	// EsTreeGive for a std::vector<FileData*>
	inline void setFiles(void* out, FileData* const* files, size_t count) noexcept
	{
		static_cast<std::vector<FileData*>*>(out)->assign(files, files + count);
	}
}   // namespace GameTree

#endif   // ES_APP_GAME_TREE_H
