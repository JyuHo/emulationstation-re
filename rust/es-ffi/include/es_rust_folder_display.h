#pragma once
#ifndef ES_RUST_FOLDER_DISPLAY_H
#define ES_RUST_FOLDER_DISPLAY_H

// The children of a folder that a view shows, the scores of a search, the rules of the sort, and
// the walk to the folder of a cursor (es-utils/src/folder_display.rs).
// C++ keeps the FolderData, FileData, filter index, settings and FileSorts. Handles are opaque to
// Rust and are passed back unchanged. A null handle is ignored rather than dereferenced; the
// callbacks only use their handles during the call and copy a text before returning.

#include "es_rust_text.h"

extern "C"
{
	// What the rules need from C++. The callbacks named after objects and settings only read them.
	struct EsFolderDisplayHost
	{
		void* context;   // given back to every callback

		// Objects and their links
		void* (*system)(void* context, void* folder);       // FolderData::getSystem(), or null
		void* (*source)(void* context, void* file);         // FileData::getSourceFileData(), or null
		void* (*viewSystem)(void* context, void* system);   // CollectionSystemManager::getSystemToView(), or null
		bool (*isGame)(void* context, void* file);          // getType() == GAME
		bool (*isFolder)(void* context, void* file);        // getType() == FOLDER
		bool (*isVirtualStorage)(void* context, void* folder);
		bool (*hidden)(void* context, void* file);
		bool (*kidGame)(void* context, void* file);
		size_t (*childCount)(void* context, void* folder);
		void (*fileName)(void* context, void* file, void* out, EsAppend append);
		void* (*uniqueGame)(void* context, void* folder);   // findUniqueGameForFolder(), or null

		// Systems and settings
		void (*systemName)(void* context, void* system, void* out, EsAppend append);
		void (*folderViewMode)(void* context, void* system, void* out, EsAppend append);
		bool (*isGameSystem)(void* context, void* system);
		bool (*isCollection)(void* context, void* system);
		bool (*isGroupChild)(void* context, void* system);
		// Settings::getString(system name + ".ShowHiddenFiles") and ".HiddenExt"
		void (*systemShowHidden)(void* context, void* system, void* out, EsAppend append);
		void (*systemHiddenExtensions)(void* context, void* system, void* out, EsAppend append);
		bool (*showFavoritesFirst)(void* context, void* system);
		bool (*showHiddenFiles)(void* context);       // Settings::ShowHiddenFiles()
		bool (*forceDisableFilters)(void* context);   // Settings "ForceDisableFilters"
		bool (*showFoldersFirst)(void* context);      // Settings::ShowFoldersFirst()
		bool (*isKiosk)(void* context);
		bool (*isKid)(void* context);

		// The items of the folder and its filter index
		// flat: getFlatGameList(false, viewSystem); otherwise getChildren(). Adds each item to `out`.
		void (*items)(void* context, void* folder, bool flat, void* viewSystem, void* out,
		    void (*add)(void* out, void* file));
		// For each item, 1 when GameVersions::hiddenVersions hides its source file, else 0.
		void (*hiddenVersions)(void* context, const void* const* items, size_t count, bool isCollection, uint8_t* hidden);
		void* (*index)(void* context, void* system);   // SystemData::getIndex(false), or null
		bool (*indexIsFiltered)(void* context, void* index);
		int32_t (*indexScore)(void* context, void* index, void* file);   // FileFilterIndex::showFile()
		bool (*indexHasRelevancy)(void* context, void* index);

		// The recursive search of a cursor
		// FolderData::getChildrenListToDisplay(), after filtering and sorting. Adds each item to `out`.
		void (*displayedChildren)(void* context, void* folder, void* out,
		    void (*add)(void* out, void* file));
		void (*stackPush)(void* context, void* folder);   // std::stack<FileData*>
		void (*stackPop)(void* context);
		bool (*stackEmpty)(void* context);
	};

	typedef void (*EsFolderAddFile)(void* out, void* file);

	struct EsFolderDisplayRules
	{
		bool useScores;   // FileSorts::Rules::scores = the scores given to addScore
		bool foldersFirst;
		bool favoritesFirst;
	};

	// Fills the filtered items, the scores to sort and the rules of the sort, without sorting them.
	void es_folder_display_list(const EsFolderDisplayHost* host, void* folder, void* itemsOut, EsFolderAddFile addItem,
	    void* scoresOut, void (*addScore)(void* out, void* file, int32_t score), EsFolderDisplayRules* rules);

	// FolderData::findChildrenListToDisplayAtCursor. True when the old method returned a list (given to
	// `addResult`, possibly empty), false when it returned null. The stack is updated during the walk.
	bool es_folder_find_at_cursor(const EsFolderDisplayHost* host, void* folder, void* toFind, void* resultOut,
	    EsFolderAddFile addResult);
}

#endif   // ES_RUST_FOLDER_DISPLAY_H
